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
    if (开关.藏匿物 && BoxName == u8"三角蚌")return true;
    if (开关.高级储物箱 && BoxName == u8"反应堆容器")return true;
    if (开关.保险箱 && BoxName == u8"哈夫克返回舱")return true;
    if (开关.电脑机箱 && BoxName == u8"坏掉的电视")return true;
    if (开关.收纳盒 && BoxName == u8"壁柜")return true;
    if (开关.藏匿物 && BoxName == u8"夹层")return true;
    if (开关.高级储物箱 && BoxName == u8"屏蔽箱")return true;
    if (开关.高级储物箱 && BoxName == u8"工业金属储物箱")return true;
    if (开关.工具柜 && BoxName == u8"应急柜")return true;
    if (开关.垃圾箱 && BoxName == u8"废料桶")return true;
    if (开关.高级储物箱 && BoxName == u8"放射性储物箱")return true;
    if (开关.收纳盒 && BoxName == u8"文件柜")return true;
    if (开关.手提箱 && BoxName == u8"旅行箱")return true;
    if (开关.登山包 && BoxName == u8"核燃料背包")return true;
    if (开关.高级储物箱 && BoxName == u8"水泥车")return true;
    if (开关.野外物资箱 && BoxName == u8"活动物资箱")return true;
    if (开关.航空储物箱 && BoxName == u8"火箭储物仓")return true;
    if (开关.弹药箱 && BoxName == u8"燃料棒")return true;
    if (开关.收纳盒 && BoxName == u8"监狱马桶")return true;
    if (开关.航空储物箱 && BoxName == u8"直升机物资箱")return true;
    if (开关.藏匿物 && BoxName == u8"真理之口")return true;
    if (开关.藏匿物 && BoxName == u8"神秘箱")return true;
    if (开关.藏匿物 && BoxName == u8"祭坛")return true;
    if (开关.电脑机箱 && BoxName == u8"笔记本电脑")return true;
    if (开关.保险箱 && BoxName == u8"航天返回舱")return true;
    if (开关.医疗物资堆 && BoxName == u8"药品保温箱")return true;
    if (开关.垃圾箱 && BoxName == u8"辐射废料箱")return true;
    if (开关.保险箱 && BoxName == u8"金币堆")return true;
    if (开关.一件衣服 && BoxName == u8"防护服")return true;
    if (开关.大武器箱 && BoxName == u8"阿萨拉卫队武器箱")return true;
    if (开关.旅行包 && BoxName == u8"随身包")return true;
    if (开关.登山包 && BoxName == u8"鞍袋")return true;
    if (开关.收纳盒 && BoxName == u8"马桶")return true;
    if (开关.电脑机箱 && BoxName == u8"骇客电脑")return true;
    if (开关.藏匿物 && BoxName == u8"鳄鱼巢穴")return true;

    return false;
}

PBox GetIsPBoxinfo(int BoxID) {
    if (BoxID == 701)return { u8"应急柜", D工具柜, To_ImColor(开关.工具柜颜色) };
    if (BoxID == 900)return { u8"骇客电脑", D电脑机箱, To_ImColor(开关.电脑机箱颜色) };
    if (BoxID == 901)return { u8"随身包", D旅行包, To_ImColor(开关.旅行包颜色) };
    if (BoxID == 902)return { u8"快递箱", D快递箱, To_ImColor(开关.快递箱颜色) };
    if (BoxID == 903)return { u8"旅行箱", D手提箱, To_ImColor(开关.手提箱颜色) };
    if (BoxID == 904)return { u8"医疗包", D医疗包, To_ImColor(开关.医疗包颜色) };
    if (BoxID == 905)return { u8"医疗包", D医疗包, To_ImColor(开关.医疗包颜色) };
    if (BoxID == 906)return { u8"收纳盒", D收纳盒, To_ImColor(开关.收纳盒颜色) };
    if (BoxID == 908)return { u8"阿萨拉卫队武器箱", D大武器箱, To_ImColor(开关.大武器箱颜色) };
    if (BoxID == 909)return { u8"电脑机箱", D电脑机箱, To_ImColor(开关.电脑机箱颜色) };
    if (BoxID == 910)return { u8"坏掉的电视", D电脑机箱, To_ImColor(开关.电脑机箱颜色) };
    if (BoxID == 913)return { u8"垃圾箱", D垃圾箱, To_ImColor(开关.垃圾箱颜色) };
    if (BoxID == 914)return { u8"抽屉柜", D抽屉柜, To_ImColor(开关.抽屉柜颜色) };
    if (BoxID == 916)return { u8"一件衣服", D一件衣服, To_ImColor(开关.一件衣服颜色) };
    if (BoxID == 920)return { u8"保险箱", D保险箱, To_ImColor(开关.保险箱颜色) };
    if (BoxID == 922)return { u8"马桶", D收纳盒, To_ImColor(开关.收纳盒颜色) };
    if (BoxID == 924)return { u8"垃圾箱", D垃圾箱, To_ImColor(开关.垃圾箱颜色) };
    if (BoxID == 925)return { u8"鞍袋", D登山包, To_ImColor(开关.登山包颜色) };
    if (BoxID == 926)return { u8"大武器箱", D大武器箱, To_ImColor(开关.大武器箱颜色) };
    if (BoxID == 927)return { u8"旅行包", D旅行包, To_ImColor(开关.旅行包颜色) };
    if (BoxID == 930)return { u8"鸟窝", D鸟窝, To_ImColor(开关.鸟窝颜色) };
    if (BoxID == 931)return { u8"笔记本电脑", D电脑机箱, To_ImColor(开关.电脑机箱颜色) };
    if (BoxID == 933)return { u8"弹药箱", D弹药箱, To_ImColor(开关.弹药箱颜色) };
    if (BoxID == 934)return { u8"高级旅行箱", D高级旅行箱, To_ImColor(开关.高级旅行箱颜色) };
    if (BoxID == 936)return { u8"工具柜", D工具柜, To_ImColor(开关.工具柜颜色) };
    if (BoxID == 937)return { u8"服务器", D服务器, To_ImColor(开关.服务器颜色) };
    if (BoxID == 938)return { u8"手提箱", D手提箱, To_ImColor(开关.手提箱颜色) };
    if (BoxID == 940)return { u8"医疗物资堆", D医疗物资堆, To_ImColor(开关.医疗物资堆颜色) };
    if (BoxID == 943)return { u8"航空储物箱", D航空储物箱, To_ImColor(开关.航空储物箱颜色) };
    if (BoxID == 945)return { u8"快递箱", D快递箱, To_ImColor(开关.快递箱颜色) };
    if (BoxID == 946)return { u8"藏匿物", D藏匿物, To_ImColor(开关.藏匿物颜色) };
    if (BoxID == 947)return { u8"一件衣服", D一件衣服, To_ImColor(开关.一件衣服颜色) };
    if (BoxID == 948)return { u8"野外物资箱", D野外物资箱, To_ImColor(开关.野外物资箱颜色) };
    if (BoxID == 949)return { u8"壁柜", D收纳盒, To_ImColor(开关.收纳盒颜色) };
    if (BoxID == 950)return { u8"小保险箱", D小保险箱, To_ImColor(开关.小保险箱颜色) };
    if (BoxID == 951)return { u8"祭坛", D藏匿物, To_ImColor(开关.藏匿物颜色) };
    if (BoxID == 952)return { u8"文件柜", D收纳盒, To_ImColor(开关.收纳盒颜色) };
    if (BoxID == 954)return { u8"火箭储物仓", D航空储物箱, To_ImColor(开关.航空储物箱颜色) };
    if (BoxID == 955)return { u8"水泥车", D高级储物箱, To_ImColor(开关.高级储物箱颜色) };
    if (BoxID == 956)return { u8"登山包", D登山包, To_ImColor(开关.登山包颜色) };
    if (BoxID == 957)return { u8"高级储物箱", D高级储物箱, To_ImColor(开关.高级储物箱颜色) };
    if (BoxID == 958)return { u8"直升机物资箱", D航空储物箱, To_ImColor(开关.航空储物箱颜色) };
    if (BoxID == 962)return { u8"哈夫克返回舱", D保险箱, To_ImColor(开关.保险箱颜色) };
    if (BoxID == 963)return { u8"航天返回舱", D保险箱, To_ImColor(开关.保险箱颜色) };
    if (BoxID == 964)return { u8"航天返回舱", D保险箱, To_ImColor(开关.保险箱颜色) };
    if (BoxID == 965)return { u8"航天返回舱", D保险箱, To_ImColor(开关.保险箱颜色) };
    if (BoxID == 966)return { u8"航天返回舱", D保险箱, To_ImColor(开关.保险箱颜色) };
    if (BoxID == 967)return { u8"航天返回舱", D保险箱, To_ImColor(开关.保险箱颜色) };
    if (BoxID == 968)return { u8"鳄鱼巢穴", D藏匿物, To_ImColor(开关.藏匿物颜色) };
    if (BoxID == 970)return { u8"监狱马桶", D收纳盒, To_ImColor(开关.收纳盒颜色) };
    if (BoxID == 971)return { u8"三角蚌", D藏匿物, To_ImColor(开关.藏匿物颜色) };
    if (BoxID == 972)return { u8"神秘箱", D藏匿物, To_ImColor(开关.藏匿物颜色) };
    if (BoxID == 973)return { u8"活动物资箱", D野外物资箱, To_ImColor(开关.野外物资箱颜色) };
    if (BoxID == 974)return { u8"真理之口", D藏匿物, To_ImColor(开关.藏匿物颜色) };
    if (BoxID == 975)return { u8"快递箱", D快递箱, To_ImColor(开关.快递箱颜色) };
    if (BoxID == 976)return { u8"手提箱", D手提箱, To_ImColor(开关.手提箱颜色) };
    if (BoxID == 982)return { u8"夹层", D藏匿物, To_ImColor(开关.藏匿物颜色) };
    if (BoxID == 985)return { u8"金币堆", D保险箱, To_ImColor(开关.保险箱颜色) };
    if (BoxID == 986)return { u8"药品保温箱", D医疗物资堆, To_ImColor(开关.医疗物资堆颜色) };
    if (BoxID == 987)return { u8"防护服", D一件衣服, To_ImColor(开关.一件衣服颜色) };
    if (BoxID == 988)return { u8"辐射废料箱", D垃圾箱, To_ImColor(开关.垃圾箱颜色) };
    if (BoxID == 989)return { u8"工业金属储物箱", D高级储物箱, To_ImColor(开关.高级储物箱颜色) };
    if (BoxID == 990)return { u8"核燃料背包", D登山包, To_ImColor(开关.登山包颜色) };
    if (BoxID == 991)return { u8"废料桶", D垃圾箱, To_ImColor(开关.垃圾箱颜色) };
    if (BoxID == 992)return { u8"放射性储物箱", D高级储物箱, To_ImColor(开关.高级储物箱颜色) };
    if (BoxID == 993)return { u8"反应堆容器", D高级储物箱, To_ImColor(开关.高级储物箱颜色) };
    if (BoxID == 994)return { u8"屏蔽箱", D高级储物箱, To_ImColor(开关.高级储物箱颜色) };
    if (BoxID == 995)return { u8"燃料棒", D弹药箱, To_ImColor(开关.弹药箱颜色) };
    if (BoxID == 999)return { u8"保险箱", D保险箱, To_ImColor(开关.保险箱颜色) };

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
    {2100654105,u8"威龙"},
    {2100654106,u8"骇爪"},
    {2100654107,u8"蜂医"},
    {2100654108,u8"露娜"},
    {2100654109,u8"牧羊人"},
    {2100654110,u8"红狼"},
    {2100654115,u8"乌鲁鲁"},
    {2100654116,u8"蛊"},
    {2100654117,u8"深蓝"},
    {2100654118,u8"无名"},
    {2100654119,u8"疾风"},
    {2100654120,u8"银翼"},
    {2100654121,u8"比特"},
    {2100654122,u8"赤枭"},
    {2100654123,u8"赤枭亲卫"},
    {2100654124,u8"赤枭亲卫"},
    {2100654125,u8"蝶"},
    {2100654126,u8"回响"},
    {2100654127,u8"液氮"},
    {2100654128,u8"德穆兰"},
    {2100654129,u8"德穆兰副官"},
    {2100654130,u8"德穆兰副官"},
    {2100654131,u8"旅人"},
    {2100654132,u8"野火"}
};

std::string GetHeroName(uint64_t operatorCode) {
    // HeroId (880000000xx) and operator code (2100654xxx) both refer to the same operator.
    if (operatorCode >= 88000000000ULL && operatorCode < 88100000000ULL) {
        uint64_t suffix = operatorCode - 88000000000ULL;
        if (suffix >= 1 && suffix <= 999) {
            operatorCode = 2100654080ULL + suffix;
        }
    }
    auto it = operatorMap.find(static_cast<int>(operatorCode));
    if (it != operatorMap.end()) {
        return it->second;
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
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010001006, sizeof(A11010001006), &info, pump, &DA11010001006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010002005, sizeof(A11010002005), &info, pump, &DA11010002005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010003006, sizeof(A11010003006), &info, pump, &DA11010003006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010004005, sizeof(A11010004005), &info, pump, &DA11010004005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010004007, sizeof(A11010004007), &info, pump, &DA11010004007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010004008, sizeof(A11010004008), &info, pump, &DA11010004008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010005011, sizeof(A11010005011), &info, pump, &DA11010005011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010005012, sizeof(A11010005012), &info, pump, &DA11010005012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010005013, sizeof(A11010005013), &info, pump, &DA11010005013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010006001, sizeof(A11010006001), &info, pump, &DA11010006001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11010006005, sizeof(A11010006005), &info, pump, &DA11010006005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050004008, sizeof(A11050004008), &info, pump, &DA11050004008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050004009, sizeof(A11050004009), &info, pump, &DA11050004009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050005007, sizeof(A11050005007), &info, pump, &DA11050005007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050005008, sizeof(A11050005008), &info, pump, &DA11050005008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11050005009, sizeof(A11050005009), &info, pump, &DA11050005009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11070004005, sizeof(A11070004005), &info, pump, &DA11070004005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11070005002, sizeof(A11070005002), &info, pump, &DA11070005002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080004006, sizeof(A11080004006), &info, pump, &DA11080004006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11080005005, sizeof(A11080005005), &info, pump, &DA11080005005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000001, sizeof(A11090000001), &info, pump, &DA11090000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000002, sizeof(A11090000002), &info, pump, &DA11090000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000003, sizeof(A11090000003), &info, pump, &DA11090000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000004, sizeof(A11090000004), &info, pump, &DA11090000004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000012, sizeof(A11090000012), &info, pump, &DA11090000012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000013, sizeof(A11090000013), &info, pump, &DA11090000013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000014, sizeof(A11090000014), &info, pump, &DA11090000014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000022, sizeof(A11090000022), &info, pump, &DA11090000022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000023, sizeof(A11090000023), &info, pump, &DA11090000023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000024, sizeof(A11090000024), &info, pump, &DA11090000024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000032, sizeof(A11090000032), &info, pump, &DA11090000032, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000033, sizeof(A11090000033), &info, pump, &DA11090000033, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000034, sizeof(A11090000034), &info, pump, &DA11090000034, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000042, sizeof(A11090000042), &info, pump, &DA11090000042, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000043, sizeof(A11090000043), &info, pump, &DA11090000043, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000044, sizeof(A11090000044), &info, pump, &DA11090000044, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000052, sizeof(A11090000052), &info, pump, &DA11090000052, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000053, sizeof(A11090000053), &info, pump, &DA11090000053, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000054, sizeof(A11090000054), &info, pump, &DA11090000054, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000062, sizeof(A11090000062), &info, pump, &DA11090000062, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000063, sizeof(A11090000063), &info, pump, &DA11090000063, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000064, sizeof(A11090000064), &info, pump, &DA11090000064, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000072, sizeof(A11090000072), &info, pump, &DA11090000072, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000073, sizeof(A11090000073), &info, pump, &DA11090000073, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000074, sizeof(A11090000074), &info, pump, &DA11090000074, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000082, sizeof(A11090000082), &info, pump, &DA11090000082, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000083, sizeof(A11090000083), &info, pump, &DA11090000083, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000084, sizeof(A11090000084), &info, pump, &DA11090000084, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000092, sizeof(A11090000092), &info, pump, &DA11090000092, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000093, sizeof(A11090000093), &info, pump, &DA11090000093, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000094, sizeof(A11090000094), &info, pump, &DA11090000094, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000102, sizeof(A11090000102), &info, pump, &DA11090000102, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000103, sizeof(A11090000103), &info, pump, &DA11090000103, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000104, sizeof(A11090000104), &info, pump, &DA11090000104, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000112, sizeof(A11090000112), &info, pump, &DA11090000112, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000113, sizeof(A11090000113), &info, pump, &DA11090000113, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000114, sizeof(A11090000114), &info, pump, &DA11090000114, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000122, sizeof(A11090000122), &info, pump, &DA11090000122, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000123, sizeof(A11090000123), &info, pump, &DA11090000123, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000124, sizeof(A11090000124), &info, pump, &DA11090000124, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11090000993, sizeof(A11090000993), &info, pump, &DA11090000993, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11100001001, sizeof(A11100001001), &info, pump, &DA11100001001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11100200001, sizeof(A11100200001), &info, pump, &DA11100200001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000001, sizeof(A11120000001), &info, pump, &DA11120000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000002, sizeof(A11120000002), &info, pump, &DA11120000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000003, sizeof(A11120000003), &info, pump, &DA11120000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000004, sizeof(A11120000004), &info, pump, &DA11120000004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000005, sizeof(A11120000005), &info, pump, &DA11120000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000006, sizeof(A11120000006), &info, pump, &DA11120000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000007, sizeof(A11120000007), &info, pump, &DA11120000007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000008, sizeof(A11120000008), &info, pump, &DA11120000008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000009, sizeof(A11120000009), &info, pump, &DA11120000009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000012, sizeof(A11120000012), &info, pump, &DA11120000012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000013, sizeof(A11120000013), &info, pump, &DA11120000013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000014, sizeof(A11120000014), &info, pump, &DA11120000014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000015, sizeof(A11120000015), &info, pump, &DA11120000015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000022, sizeof(A11120000022), &info, pump, &DA11120000022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000023, sizeof(A11120000023), &info, pump, &DA11120000023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000024, sizeof(A11120000024), &info, pump, &DA11120000024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000025, sizeof(A11120000025), &info, pump, &DA11120000025, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000032, sizeof(A11120000032), &info, pump, &DA11120000032, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000033, sizeof(A11120000033), &info, pump, &DA11120000033, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000034, sizeof(A11120000034), &info, pump, &DA11120000034, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000035, sizeof(A11120000035), &info, pump, &DA11120000035, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000042, sizeof(A11120000042), &info, pump, &DA11120000042, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000043, sizeof(A11120000043), &info, pump, &DA11120000043, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000044, sizeof(A11120000044), &info, pump, &DA11120000044, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A11120000045, sizeof(A11120000045), &info, pump, &DA11120000045, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000354, sizeof(A13020000354), &info, pump, &DA13020000354, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000377, sizeof(A13020000377), &info, pump, &DA13020000377, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000415, sizeof(A13020000415), &info, pump, &DA13020000415, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000417, sizeof(A13020000417), &info, pump, &DA13020000417, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000468, sizeof(A13020000468), &info, pump, &DA13020000468, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000509, sizeof(A13020000509), &info, pump, &DA13020000509, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000527, sizeof(A13020000527), &info, pump, &DA13020000527, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000556, sizeof(A13020000556), &info, pump, &DA13020000556, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000557, sizeof(A13020000557), &info, pump, &DA13020000557, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000559, sizeof(A13020000559), &info, pump, &DA13020000559, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000560, sizeof(A13020000560), &info, pump, &DA13020000560, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000561, sizeof(A13020000561), &info, pump, &DA13020000561, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000563, sizeof(A13020000563), &info, pump, &DA13020000563, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000564, sizeof(A13020000564), &info, pump, &DA13020000564, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000568, sizeof(A13020000568), &info, pump, &DA13020000568, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000569, sizeof(A13020000569), &info, pump, &DA13020000569, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000570, sizeof(A13020000570), &info, pump, &DA13020000570, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000572, sizeof(A13020000572), &info, pump, &DA13020000572, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000573, sizeof(A13020000573), &info, pump, &DA13020000573, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000578, sizeof(A13020000578), &info, pump, &DA13020000578, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000579, sizeof(A13020000579), &info, pump, &DA13020000579, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000590, sizeof(A13020000590), &info, pump, &DA13020000590, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000591, sizeof(A13020000591), &info, pump, &DA13020000591, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000592, sizeof(A13020000592), &info, pump, &DA13020000592, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000593, sizeof(A13020000593), &info, pump, &DA13020000593, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000594, sizeof(A13020000594), &info, pump, &DA13020000594, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000595, sizeof(A13020000595), &info, pump, &DA13020000595, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000599, sizeof(A13020000599), &info, pump, &DA13020000599, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000600, sizeof(A13020000600), &info, pump, &DA13020000600, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000601, sizeof(A13020000601), &info, pump, &DA13020000601, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000602, sizeof(A13020000602), &info, pump, &DA13020000602, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000603, sizeof(A13020000603), &info, pump, &DA13020000603, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000607, sizeof(A13020000607), &info, pump, &DA13020000607, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000608, sizeof(A13020000608), &info, pump, &DA13020000608, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000615, sizeof(A13020000615), &info, pump, &DA13020000615, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000616, sizeof(A13020000616), &info, pump, &DA13020000616, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000627, sizeof(A13020000627), &info, pump, &DA13020000627, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000630, sizeof(A13020000630), &info, pump, &DA13020000630, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13020000631, sizeof(A13020000631), &info, pump, &DA13020000631, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000191, sizeof(A13030000191), &info, pump, &DA13030000191, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000194, sizeof(A13030000194), &info, pump, &DA13030000194, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000198, sizeof(A13030000198), &info, pump, &DA13030000198, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000205, sizeof(A13030000205), &info, pump, &DA13030000205, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000207, sizeof(A13030000207), &info, pump, &DA13030000207, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000210, sizeof(A13030000210), &info, pump, &DA13030000210, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000212, sizeof(A13030000212), &info, pump, &DA13030000212, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13030000213, sizeof(A13030000213), &info, pump, &DA13030000213, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000038, sizeof(A13040000038), &info, pump, &DA13040000038, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000177, sizeof(A13040000177), &info, pump, &DA13040000177, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000205, sizeof(A13040000205), &info, pump, &DA13040000205, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000206, sizeof(A13040000206), &info, pump, &DA13040000206, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000207, sizeof(A13040000207), &info, pump, &DA13040000207, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000208, sizeof(A13040000208), &info, pump, &DA13040000208, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000209, sizeof(A13040000209), &info, pump, &DA13040000209, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000221, sizeof(A13040000221), &info, pump, &DA13040000221, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000224, sizeof(A13040000224), &info, pump, &DA13040000224, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000225, sizeof(A13040000225), &info, pump, &DA13040000225, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000233, sizeof(A13040000233), &info, pump, &DA13040000233, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000234, sizeof(A13040000234), &info, pump, &DA13040000234, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000235, sizeof(A13040000235), &info, pump, &DA13040000235, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000247, sizeof(A13040000247), &info, pump, &DA13040000247, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13040000252, sizeof(A13040000252), &info, pump, &DA13040000252, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000253, sizeof(A13050000253), &info, pump, &DA13050000253, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000370, sizeof(A13050000370), &info, pump, &DA13050000370, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000381, sizeof(A13050000381), &info, pump, &DA13050000381, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000402, sizeof(A13050000402), &info, pump, &DA13050000402, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000403, sizeof(A13050000403), &info, pump, &DA13050000403, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000410, sizeof(A13050000410), &info, pump, &DA13050000410, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000423, sizeof(A13050000423), &info, pump, &DA13050000423, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000425, sizeof(A13050000425), &info, pump, &DA13050000425, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13050000427, sizeof(A13050000427), &info, pump, &DA13050000427, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000018, sizeof(A13110000018), &info, pump, &DA13110000018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000021, sizeof(A13110000021), &info, pump, &DA13110000021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000024, sizeof(A13110000024), &info, pump, &DA13110000024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000025, sizeof(A13110000025), &info, pump, &DA13110000025, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000028, sizeof(A13110000028), &info, pump, &DA13110000028, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000030, sizeof(A13110000030), &info, pump, &DA13110000030, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000031, sizeof(A13110000031), &info, pump, &DA13110000031, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000033, sizeof(A13110000033), &info, pump, &DA13110000033, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000034, sizeof(A13110000034), &info, pump, &DA13110000034, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000039, sizeof(A13110000039), &info, pump, &DA13110000039, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000071, sizeof(A13110000071), &info, pump, &DA13110000071, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000094, sizeof(A13110000094), &info, pump, &DA13110000094, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000096, sizeof(A13110000096), &info, pump, &DA13110000096, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000098, sizeof(A13110000098), &info, pump, &DA13110000098, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000099, sizeof(A13110000099), &info, pump, &DA13110000099, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000102, sizeof(A13110000102), &info, pump, &DA13110000102, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13110000104, sizeof(A13110000104), &info, pump, &DA13110000104, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000308, sizeof(A13120000308), &info, pump, &DA13120000308, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000323, sizeof(A13120000323), &info, pump, &DA13120000323, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000324, sizeof(A13120000324), &info, pump, &DA13120000324, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000344, sizeof(A13120000344), &info, pump, &DA13120000344, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000359, sizeof(A13120000359), &info, pump, &DA13120000359, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000361, sizeof(A13120000361), &info, pump, &DA13120000361, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000363, sizeof(A13120000363), &info, pump, &DA13120000363, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000364, sizeof(A13120000364), &info, pump, &DA13120000364, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000365, sizeof(A13120000365), &info, pump, &DA13120000365, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000371, sizeof(A13120000371), &info, pump, &DA13120000371, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000372, sizeof(A13120000372), &info, pump, &DA13120000372, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000378, sizeof(A13120000378), &info, pump, &DA13120000378, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000379, sizeof(A13120000379), &info, pump, &DA13120000379, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000380, sizeof(A13120000380), &info, pump, &DA13120000380, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000381, sizeof(A13120000381), &info, pump, &DA13120000381, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000389, sizeof(A13120000389), &info, pump, &DA13120000389, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000392, sizeof(A13120000392), &info, pump, &DA13120000392, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000394, sizeof(A13120000394), &info, pump, &DA13120000394, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13120000395, sizeof(A13120000395), &info, pump, &DA13120000395, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000148, sizeof(A13130000148), &info, pump, &DA13130000148, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000198, sizeof(A13130000198), &info, pump, &DA13130000198, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000204, sizeof(A13130000204), &info, pump, &DA13130000204, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000210, sizeof(A13130000210), &info, pump, &DA13130000210, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000214, sizeof(A13130000214), &info, pump, &DA13130000214, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000215, sizeof(A13130000215), &info, pump, &DA13130000215, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000217, sizeof(A13130000217), &info, pump, &DA13130000217, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000224, sizeof(A13130000224), &info, pump, &DA13130000224, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000227, sizeof(A13130000227), &info, pump, &DA13130000227, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000229, sizeof(A13130000229), &info, pump, &DA13130000229, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13130000235, sizeof(A13130000235), &info, pump, &DA13130000235, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000043, sizeof(A13140000043), &info, pump, &DA13140000043, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13140000044, sizeof(A13140000044), &info, pump, &DA13140000044, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13160000017, sizeof(A13160000017), &info, pump, &DA13160000017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13160000020, sizeof(A13160000020), &info, pump, &DA13160000020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13170000013, sizeof(A13170000013), &info, pump, &DA13170000013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13200000008, sizeof(A13200000008), &info, pump, &DA13200000008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13210000014, sizeof(A13210000014), &info, pump, &DA13210000014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13240000009, sizeof(A13240000009), &info, pump, &DA13240000009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13240000017, sizeof(A13240000017), &info, pump, &DA13240000017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13250000008, sizeof(A13250000008), &info, pump, &DA13250000008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13250000009, sizeof(A13250000009), &info, pump, &DA13250000009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13270000001, sizeof(A13270000001), &info, pump, &DA13270000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13270000002, sizeof(A13270000002), &info, pump, &DA13270000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13270000003, sizeof(A13270000003), &info, pump, &DA13270000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13280000001, sizeof(A13280000001), &info, pump, &DA13280000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13290000006, sizeof(A13290000006), &info, pump, &DA13290000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13290000014, sizeof(A13290000014), &info, pump, &DA13290000014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000003, sizeof(A13320000003), &info, pump, &DA13320000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000004, sizeof(A13320000004), &info, pump, &DA13320000004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000006, sizeof(A13320000006), &info, pump, &DA13320000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000007, sizeof(A13320000007), &info, pump, &DA13320000007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000008, sizeof(A13320000008), &info, pump, &DA13320000008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000009, sizeof(A13320000009), &info, pump, &DA13320000009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000011, sizeof(A13320000011), &info, pump, &DA13320000011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000012, sizeof(A13320000012), &info, pump, &DA13320000012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000013, sizeof(A13320000013), &info, pump, &DA13320000013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000014, sizeof(A13320000014), &info, pump, &DA13320000014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000016, sizeof(A13320000016), &info, pump, &DA13320000016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000017, sizeof(A13320000017), &info, pump, &DA13320000017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000018, sizeof(A13320000018), &info, pump, &DA13320000018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000019, sizeof(A13320000019), &info, pump, &DA13320000019, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000021, sizeof(A13320000021), &info, pump, &DA13320000021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000022, sizeof(A13320000022), &info, pump, &DA13320000022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000023, sizeof(A13320000023), &info, pump, &DA13320000023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000024, sizeof(A13320000024), &info, pump, &DA13320000024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000025, sizeof(A13320000025), &info, pump, &DA13320000025, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13320000026, sizeof(A13320000026), &info, pump, &DA13320000026, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13350000001, sizeof(A13350000001), &info, pump, &DA13350000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13410000002, sizeof(A13410000002), &info, pump, &DA13410000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13420000005, sizeof(A13420000005), &info, pump, &DA13420000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030001, sizeof(A13460030001), &info, pump, &DA13460030001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030002, sizeof(A13460030002), &info, pump, &DA13460030002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030003, sizeof(A13460030003), &info, pump, &DA13460030003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030004, sizeof(A13460030004), &info, pump, &DA13460030004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030005, sizeof(A13460030005), &info, pump, &DA13460030005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030006, sizeof(A13460030006), &info, pump, &DA13460030006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030007, sizeof(A13460030007), &info, pump, &DA13460030007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030008, sizeof(A13460030008), &info, pump, &DA13460030008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030009, sizeof(A13460030009), &info, pump, &DA13460030009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030010, sizeof(A13460030010), &info, pump, &DA13460030010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030011, sizeof(A13460030011), &info, pump, &DA13460030011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030012, sizeof(A13460030012), &info, pump, &DA13460030012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030013, sizeof(A13460030013), &info, pump, &DA13460030013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030014, sizeof(A13460030014), &info, pump, &DA13460030014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030015, sizeof(A13460030015), &info, pump, &DA13460030015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030016, sizeof(A13460030016), &info, pump, &DA13460030016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030017, sizeof(A13460030017), &info, pump, &DA13460030017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030018, sizeof(A13460030018), &info, pump, &DA13460030018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030019, sizeof(A13460030019), &info, pump, &DA13460030019, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030020, sizeof(A13460030020), &info, pump, &DA13460030020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030021, sizeof(A13460030021), &info, pump, &DA13460030021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030022, sizeof(A13460030022), &info, pump, &DA13460030022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030023, sizeof(A13460030023), &info, pump, &DA13460030023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030024, sizeof(A13460030024), &info, pump, &DA13460030024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030025, sizeof(A13460030025), &info, pump, &DA13460030025, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030026, sizeof(A13460030026), &info, pump, &DA13460030026, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030027, sizeof(A13460030027), &info, pump, &DA13460030027, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030028, sizeof(A13460030028), &info, pump, &DA13460030028, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030029, sizeof(A13460030029), &info, pump, &DA13460030029, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030030, sizeof(A13460030030), &info, pump, &DA13460030030, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030031, sizeof(A13460030031), &info, pump, &DA13460030031, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030032, sizeof(A13460030032), &info, pump, &DA13460030032, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030033, sizeof(A13460030033), &info, pump, &DA13460030033, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030034, sizeof(A13460030034), &info, pump, &DA13460030034, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030035, sizeof(A13460030035), &info, pump, &DA13460030035, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030036, sizeof(A13460030036), &info, pump, &DA13460030036, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030037, sizeof(A13460030037), &info, pump, &DA13460030037, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030038, sizeof(A13460030038), &info, pump, &DA13460030038, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030039, sizeof(A13460030039), &info, pump, &DA13460030039, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030040, sizeof(A13460030040), &info, pump, &DA13460030040, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030041, sizeof(A13460030041), &info, pump, &DA13460030041, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030042, sizeof(A13460030042), &info, pump, &DA13460030042, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030043, sizeof(A13460030043), &info, pump, &DA13460030043, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030044, sizeof(A13460030044), &info, pump, &DA13460030044, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030045, sizeof(A13460030045), &info, pump, &DA13460030045, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030046, sizeof(A13460030046), &info, pump, &DA13460030046, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030047, sizeof(A13460030047), &info, pump, &DA13460030047, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030048, sizeof(A13460030048), &info, pump, &DA13460030048, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030049, sizeof(A13460030049), &info, pump, &DA13460030049, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030050, sizeof(A13460030050), &info, pump, &DA13460030050, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030051, sizeof(A13460030051), &info, pump, &DA13460030051, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030052, sizeof(A13460030052), &info, pump, &DA13460030052, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030053, sizeof(A13460030053), &info, pump, &DA13460030053, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030054, sizeof(A13460030054), &info, pump, &DA13460030054, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030055, sizeof(A13460030055), &info, pump, &DA13460030055, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030056, sizeof(A13460030056), &info, pump, &DA13460030056, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030065, sizeof(A13460030065), &info, pump, &DA13460030065, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030066, sizeof(A13460030066), &info, pump, &DA13460030066, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030067, sizeof(A13460030067), &info, pump, &DA13460030067, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030068, sizeof(A13460030068), &info, pump, &DA13460030068, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030069, sizeof(A13460030069), &info, pump, &DA13460030069, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030070, sizeof(A13460030070), &info, pump, &DA13460030070, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030071, sizeof(A13460030071), &info, pump, &DA13460030071, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030072, sizeof(A13460030072), &info, pump, &DA13460030072, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030073, sizeof(A13460030073), &info, pump, &DA13460030073, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030074, sizeof(A13460030074), &info, pump, &DA13460030074, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030075, sizeof(A13460030075), &info, pump, &DA13460030075, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030076, sizeof(A13460030076), &info, pump, &DA13460030076, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030077, sizeof(A13460030077), &info, pump, &DA13460030077, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030079, sizeof(A13460030079), &info, pump, &DA13460030079, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030088, sizeof(A13460030088), &info, pump, &DA13460030088, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030089, sizeof(A13460030089), &info, pump, &DA13460030089, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030090, sizeof(A13460030090), &info, pump, &DA13460030090, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030091, sizeof(A13460030091), &info, pump, &DA13460030091, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030092, sizeof(A13460030092), &info, pump, &DA13460030092, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030094, sizeof(A13460030094), &info, pump, &DA13460030094, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030095, sizeof(A13460030095), &info, pump, &DA13460030095, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030097, sizeof(A13460030097), &info, pump, &DA13460030097, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030098, sizeof(A13460030098), &info, pump, &DA13460030098, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030099, sizeof(A13460030099), &info, pump, &DA13460030099, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030100, sizeof(A13460030100), &info, pump, &DA13460030100, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030101, sizeof(A13460030101), &info, pump, &DA13460030101, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030102, sizeof(A13460030102), &info, pump, &DA13460030102, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030103, sizeof(A13460030103), &info, pump, &DA13460030103, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030104, sizeof(A13460030104), &info, pump, &DA13460030104, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030105, sizeof(A13460030105), &info, pump, &DA13460030105, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030106, sizeof(A13460030106), &info, pump, &DA13460030106, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030107, sizeof(A13460030107), &info, pump, &DA13460030107, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030108, sizeof(A13460030108), &info, pump, &DA13460030108, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030117, sizeof(A13460030117), &info, pump, &DA13460030117, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030118, sizeof(A13460030118), &info, pump, &DA13460030118, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030119, sizeof(A13460030119), &info, pump, &DA13460030119, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030120, sizeof(A13460030120), &info, pump, &DA13460030120, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030121, sizeof(A13460030121), &info, pump, &DA13460030121, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030122, sizeof(A13460030122), &info, pump, &DA13460030122, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030123, sizeof(A13460030123), &info, pump, &DA13460030123, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030124, sizeof(A13460030124), &info, pump, &DA13460030124, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030125, sizeof(A13460030125), &info, pump, &DA13460030125, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030126, sizeof(A13460030126), &info, pump, &DA13460030126, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030127, sizeof(A13460030127), &info, pump, &DA13460030127, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030128, sizeof(A13460030128), &info, pump, &DA13460030128, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030130, sizeof(A13460030130), &info, pump, &DA13460030130, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030134, sizeof(A13460030134), &info, pump, &DA13460030134, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030145, sizeof(A13460030145), &info, pump, &DA13460030145, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030146, sizeof(A13460030146), &info, pump, &DA13460030146, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030148, sizeof(A13460030148), &info, pump, &DA13460030148, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030149, sizeof(A13460030149), &info, pump, &DA13460030149, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030150, sizeof(A13460030150), &info, pump, &DA13460030150, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030151, sizeof(A13460030151), &info, pump, &DA13460030151, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030152, sizeof(A13460030152), &info, pump, &DA13460030152, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030153, sizeof(A13460030153), &info, pump, &DA13460030153, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030154, sizeof(A13460030154), &info, pump, &DA13460030154, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030155, sizeof(A13460030155), &info, pump, &DA13460030155, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460030156, sizeof(A13460030156), &info, pump, &DA13460030156, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040059, sizeof(A13460040059), &info, pump, &DA13460040059, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040060, sizeof(A13460040060), &info, pump, &DA13460040060, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040061, sizeof(A13460040061), &info, pump, &DA13460040061, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040062, sizeof(A13460040062), &info, pump, &DA13460040062, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040063, sizeof(A13460040063), &info, pump, &DA13460040063, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040078, sizeof(A13460040078), &info, pump, &DA13460040078, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040080, sizeof(A13460040080), &info, pump, &DA13460040080, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040081, sizeof(A13460040081), &info, pump, &DA13460040081, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040082, sizeof(A13460040082), &info, pump, &DA13460040082, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040083, sizeof(A13460040083), &info, pump, &DA13460040083, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040085, sizeof(A13460040085), &info, pump, &DA13460040085, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040086, sizeof(A13460040086), &info, pump, &DA13460040086, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040087, sizeof(A13460040087), &info, pump, &DA13460040087, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040096, sizeof(A13460040096), &info, pump, &DA13460040096, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040109, sizeof(A13460040109), &info, pump, &DA13460040109, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040157, sizeof(A13460040157), &info, pump, &DA13460040157, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040158, sizeof(A13460040158), &info, pump, &DA13460040158, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040159, sizeof(A13460040159), &info, pump, &DA13460040159, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040160, sizeof(A13460040160), &info, pump, &DA13460040160, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040161, sizeof(A13460040161), &info, pump, &DA13460040161, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040162, sizeof(A13460040162), &info, pump, &DA13460040162, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040180, sizeof(A13460040180), &info, pump, &DA13460040180, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040181, sizeof(A13460040181), &info, pump, &DA13460040181, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040182, sizeof(A13460040182), &info, pump, &DA13460040182, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040183, sizeof(A13460040183), &info, pump, &DA13460040183, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040184, sizeof(A13460040184), &info, pump, &DA13460040184, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040185, sizeof(A13460040185), &info, pump, &DA13460040185, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040186, sizeof(A13460040186), &info, pump, &DA13460040186, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040187, sizeof(A13460040187), &info, pump, &DA13460040187, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040188, sizeof(A13460040188), &info, pump, &DA13460040188, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040189, sizeof(A13460040189), &info, pump, &DA13460040189, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040190, sizeof(A13460040190), &info, pump, &DA13460040190, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040191, sizeof(A13460040191), &info, pump, &DA13460040191, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040192, sizeof(A13460040192), &info, pump, &DA13460040192, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040193, sizeof(A13460040193), &info, pump, &DA13460040193, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040197, sizeof(A13460040197), &info, pump, &DA13460040197, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040198, sizeof(A13460040198), &info, pump, &DA13460040198, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040210, sizeof(A13460040210), &info, pump, &DA13460040210, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040211, sizeof(A13460040211), &info, pump, &DA13460040211, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040212, sizeof(A13460040212), &info, pump, &DA13460040212, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040213, sizeof(A13460040213), &info, pump, &DA13460040213, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040214, sizeof(A13460040214), &info, pump, &DA13460040214, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040215, sizeof(A13460040215), &info, pump, &DA13460040215, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040216, sizeof(A13460040216), &info, pump, &DA13460040216, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040217, sizeof(A13460040217), &info, pump, &DA13460040217, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040218, sizeof(A13460040218), &info, pump, &DA13460040218, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040219, sizeof(A13460040219), &info, pump, &DA13460040219, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040220, sizeof(A13460040220), &info, pump, &DA13460040220, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040223, sizeof(A13460040223), &info, pump, &DA13460040223, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040224, sizeof(A13460040224), &info, pump, &DA13460040224, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040225, sizeof(A13460040225), &info, pump, &DA13460040225, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040226, sizeof(A13460040226), &info, pump, &DA13460040226, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040227, sizeof(A13460040227), &info, pump, &DA13460040227, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040228, sizeof(A13460040228), &info, pump, &DA13460040228, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040229, sizeof(A13460040229), &info, pump, &DA13460040229, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040230, sizeof(A13460040230), &info, pump, &DA13460040230, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040231, sizeof(A13460040231), &info, pump, &DA13460040231, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040232, sizeof(A13460040232), &info, pump, &DA13460040232, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040233, sizeof(A13460040233), &info, pump, &DA13460040233, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040234, sizeof(A13460040234), &info, pump, &DA13460040234, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040235, sizeof(A13460040235), &info, pump, &DA13460040235, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040252, sizeof(A13460040252), &info, pump, &DA13460040252, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040253, sizeof(A13460040253), &info, pump, &DA13460040253, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040254, sizeof(A13460040254), &info, pump, &DA13460040254, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040256, sizeof(A13460040256), &info, pump, &DA13460040256, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040260, sizeof(A13460040260), &info, pump, &DA13460040260, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040262, sizeof(A13460040262), &info, pump, &DA13460040262, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040263, sizeof(A13460040263), &info, pump, &DA13460040263, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040265, sizeof(A13460040265), &info, pump, &DA13460040265, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040266, sizeof(A13460040266), &info, pump, &DA13460040266, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040267, sizeof(A13460040267), &info, pump, &DA13460040267, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040269, sizeof(A13460040269), &info, pump, &DA13460040269, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040270, sizeof(A13460040270), &info, pump, &DA13460040270, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040271, sizeof(A13460040271), &info, pump, &DA13460040271, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040272, sizeof(A13460040272), &info, pump, &DA13460040272, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040273, sizeof(A13460040273), &info, pump, &DA13460040273, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040274, sizeof(A13460040274), &info, pump, &DA13460040274, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040275, sizeof(A13460040275), &info, pump, &DA13460040275, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040276, sizeof(A13460040276), &info, pump, &DA13460040276, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040277, sizeof(A13460040277), &info, pump, &DA13460040277, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460040287, sizeof(A13460040287), &info, pump, &DA13460040287, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050057, sizeof(A13460050057), &info, pump, &DA13460050057, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050156, sizeof(A13460050156), &info, pump, &DA13460050156, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050157, sizeof(A13460050157), &info, pump, &DA13460050157, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050158, sizeof(A13460050158), &info, pump, &DA13460050158, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050159, sizeof(A13460050159), &info, pump, &DA13460050159, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050160, sizeof(A13460050160), &info, pump, &DA13460050160, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050161, sizeof(A13460050161), &info, pump, &DA13460050161, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050162, sizeof(A13460050162), &info, pump, &DA13460050162, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050163, sizeof(A13460050163), &info, pump, &DA13460050163, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050164, sizeof(A13460050164), &info, pump, &DA13460050164, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050165, sizeof(A13460050165), &info, pump, &DA13460050165, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050166, sizeof(A13460050166), &info, pump, &DA13460050166, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050167, sizeof(A13460050167), &info, pump, &DA13460050167, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050169, sizeof(A13460050169), &info, pump, &DA13460050169, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050170, sizeof(A13460050170), &info, pump, &DA13460050170, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050171, sizeof(A13460050171), &info, pump, &DA13460050171, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050172, sizeof(A13460050172), &info, pump, &DA13460050172, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050173, sizeof(A13460050173), &info, pump, &DA13460050173, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050174, sizeof(A13460050174), &info, pump, &DA13460050174, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050175, sizeof(A13460050175), &info, pump, &DA13460050175, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050176, sizeof(A13460050176), &info, pump, &DA13460050176, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050177, sizeof(A13460050177), &info, pump, &DA13460050177, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050178, sizeof(A13460050178), &info, pump, &DA13460050178, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050195, sizeof(A13460050195), &info, pump, &DA13460050195, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050196, sizeof(A13460050196), &info, pump, &DA13460050196, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050207, sizeof(A13460050207), &info, pump, &DA13460050207, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050208, sizeof(A13460050208), &info, pump, &DA13460050208, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050209, sizeof(A13460050209), &info, pump, &DA13460050209, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050255, sizeof(A13460050255), &info, pump, &DA13460050255, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050258, sizeof(A13460050258), &info, pump, &DA13460050258, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050259, sizeof(A13460050259), &info, pump, &DA13460050259, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460050286, sizeof(A13460050286), &info, pump, &DA13460050286, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13460060257, sizeof(A13460060257), &info, pump, &DA13460060257, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466430006, sizeof(A13466430006), &info, pump, &DA13466430006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466430108, sizeof(A13466430108), &info, pump, &DA13466430108, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466430116, sizeof(A13466430116), &info, pump, &DA13466430116, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466430137, sizeof(A13466430137), &info, pump, &DA13466430137, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466430158, sizeof(A13466430158), &info, pump, &DA13466430158, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466430166, sizeof(A13466430166), &info, pump, &DA13466430166, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466430173, sizeof(A13466430173), &info, pump, &DA13466430173, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466430205, sizeof(A13466430205), &info, pump, &DA13466430205, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466430236, sizeof(A13466430236), &info, pump, &DA13466430236, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466430251, sizeof(A13466430251), &info, pump, &DA13466430251, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466440004, sizeof(A13466440004), &info, pump, &DA13466440004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466440005, sizeof(A13466440005), &info, pump, &DA13466440005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466440106, sizeof(A13466440106), &info, pump, &DA13466440106, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466440107, sizeof(A13466440107), &info, pump, &DA13466440107, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466440114, sizeof(A13466440114), &info, pump, &DA13466440114, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466440115, sizeof(A13466440115), &info, pump, &DA13466440115, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466440136, sizeof(A13466440136), &info, pump, &DA13466440136, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466440140, sizeof(A13466440140), &info, pump, &DA13466440140, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466440156, sizeof(A13466440156), &info, pump, &DA13466440156, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466440157, sizeof(A13466440157), &info, pump, &DA13466440157, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466440164, sizeof(A13466440164), &info, pump, &DA13466440164, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466440165, sizeof(A13466440165), &info, pump, &DA13466440165, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466440171, sizeof(A13466440171), &info, pump, &DA13466440171, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466440172, sizeof(A13466440172), &info, pump, &DA13466440172, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466440203, sizeof(A13466440203), &info, pump, &DA13466440203, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466440204, sizeof(A13466440204), &info, pump, &DA13466440204, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466440237, sizeof(A13466440237), &info, pump, &DA13466440237, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466440238, sizeof(A13466440238), &info, pump, &DA13466440238, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466440249, sizeof(A13466440249), &info, pump, &DA13466440249, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466440250, sizeof(A13466440250), &info, pump, &DA13466440250, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450001, sizeof(A13466450001), &info, pump, &DA13466450001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450002, sizeof(A13466450002), &info, pump, &DA13466450002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450003, sizeof(A13466450003), &info, pump, &DA13466450003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450008, sizeof(A13466450008), &info, pump, &DA13466450008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450102, sizeof(A13466450102), &info, pump, &DA13466450102, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450104, sizeof(A13466450104), &info, pump, &DA13466450104, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450105, sizeof(A13466450105), &info, pump, &DA13466450105, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450111, sizeof(A13466450111), &info, pump, &DA13466450111, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450112, sizeof(A13466450112), &info, pump, &DA13466450112, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450113, sizeof(A13466450113), &info, pump, &DA13466450113, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450135, sizeof(A13466450135), &info, pump, &DA13466450135, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450139, sizeof(A13466450139), &info, pump, &DA13466450139, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450141, sizeof(A13466450141), &info, pump, &DA13466450141, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450153, sizeof(A13466450153), &info, pump, &DA13466450153, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450154, sizeof(A13466450154), &info, pump, &DA13466450154, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450155, sizeof(A13466450155), &info, pump, &DA13466450155, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450160, sizeof(A13466450160), &info, pump, &DA13466450160, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450161, sizeof(A13466450161), &info, pump, &DA13466450161, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450162, sizeof(A13466450162), &info, pump, &DA13466450162, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450163, sizeof(A13466450163), &info, pump, &DA13466450163, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450168, sizeof(A13466450168), &info, pump, &DA13466450168, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450169, sizeof(A13466450169), &info, pump, &DA13466450169, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450170, sizeof(A13466450170), &info, pump, &DA13466450170, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450174, sizeof(A13466450174), &info, pump, &DA13466450174, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450200, sizeof(A13466450200), &info, pump, &DA13466450200, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450201, sizeof(A13466450201), &info, pump, &DA13466450201, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450202, sizeof(A13466450202), &info, pump, &DA13466450202, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450206, sizeof(A13466450206), &info, pump, &DA13466450206, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450239, sizeof(A13466450239), &info, pump, &DA13466450239, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450240, sizeof(A13466450240), &info, pump, &DA13466450240, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450241, sizeof(A13466450241), &info, pump, &DA13466450241, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450242, sizeof(A13466450242), &info, pump, &DA13466450242, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450245, sizeof(A13466450245), &info, pump, &DA13466450245, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450246, sizeof(A13466450246), &info, pump, &DA13466450246, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450247, sizeof(A13466450247), &info, pump, &DA13466450247, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466450248, sizeof(A13466450248), &info, pump, &DA13466450248, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466460007, sizeof(A13466460007), &info, pump, &DA13466460007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466460101, sizeof(A13466460101), &info, pump, &DA13466460101, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466460103, sizeof(A13466460103), &info, pump, &DA13466460103, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466460109, sizeof(A13466460109), &info, pump, &DA13466460109, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466460110, sizeof(A13466460110), &info, pump, &DA13466460110, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466460138, sizeof(A13466460138), &info, pump, &DA13466460138, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466460142, sizeof(A13466460142), &info, pump, &DA13466460142, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466460152, sizeof(A13466460152), &info, pump, &DA13466460152, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466460159, sizeof(A13466460159), &info, pump, &DA13466460159, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466460167, sizeof(A13466460167), &info, pump, &DA13466460167, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466460199, sizeof(A13466460199), &info, pump, &DA13466460199, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466460243, sizeof(A13466460243), &info, pump, &DA13466460243, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13466460244, sizeof(A13466460244), &info, pump, &DA13466460244, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13520000002, sizeof(A13520000002), &info, pump, &DA13520000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13520000003, sizeof(A13520000003), &info, pump, &DA13520000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13530000001, sizeof(A13530000001), &info, pump, &DA13530000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13540000002, sizeof(A13540000002), &info, pump, &DA13540000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13540000003, sizeof(A13540000003), &info, pump, &DA13540000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13560000002, sizeof(A13560000002), &info, pump, &DA13560000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13570000002, sizeof(A13570000002), &info, pump, &DA13570000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13570000003, sizeof(A13570000003), &info, pump, &DA13570000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13570000004, sizeof(A13570000004), &info, pump, &DA13570000004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13570000005, sizeof(A13570000005), &info, pump, &DA13570000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13570000006, sizeof(A13570000006), &info, pump, &DA13570000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13580000002, sizeof(A13580000002), &info, pump, &DA13580000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13580000003, sizeof(A13580000003), &info, pump, &DA13580000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13580000004, sizeof(A13580000004), &info, pump, &DA13580000004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A13580000005, sizeof(A13580000005), &info, pump, &DA13580000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14070000010, sizeof(A14070000010), &info, pump, &DA14070000010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14070000013, sizeof(A14070000013), &info, pump, &DA14070000013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14070000014, sizeof(A14070000014), &info, pump, &DA14070000014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14070000015, sizeof(A14070000015), &info, pump, &DA14070000015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14070000016, sizeof(A14070000016), &info, pump, &DA14070000016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14070000017, sizeof(A14070000017), &info, pump, &DA14070000017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14070000018, sizeof(A14070000018), &info, pump, &DA14070000018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14070000019, sizeof(A14070000019), &info, pump, &DA14070000019, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14110000001, sizeof(A14110000001), &info, pump, &DA14110000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14110000002, sizeof(A14110000002), &info, pump, &DA14110000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14110000003, sizeof(A14110000003), &info, pump, &DA14110000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000001, sizeof(A14990000001), &info, pump, &DA14990000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000005, sizeof(A14990000005), &info, pump, &DA14990000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000006, sizeof(A14990000006), &info, pump, &DA14990000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000007, sizeof(A14990000007), &info, pump, &DA14990000007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000008, sizeof(A14990000008), &info, pump, &DA14990000008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000009, sizeof(A14990000009), &info, pump, &DA14990000009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000010, sizeof(A14990000010), &info, pump, &DA14990000010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000011, sizeof(A14990000011), &info, pump, &DA14990000011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000012, sizeof(A14990000012), &info, pump, &DA14990000012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000013, sizeof(A14990000013), &info, pump, &DA14990000013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000014, sizeof(A14990000014), &info, pump, &DA14990000014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000015, sizeof(A14990000015), &info, pump, &DA14990000015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000016, sizeof(A14990000016), &info, pump, &DA14990000016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000017, sizeof(A14990000017), &info, pump, &DA14990000017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000018, sizeof(A14990000018), &info, pump, &DA14990000018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000019, sizeof(A14990000019), &info, pump, &DA14990000019, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000020, sizeof(A14990000020), &info, pump, &DA14990000020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000021, sizeof(A14990000021), &info, pump, &DA14990000021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000022, sizeof(A14990000022), &info, pump, &DA14990000022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000023, sizeof(A14990000023), &info, pump, &DA14990000023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000024, sizeof(A14990000024), &info, pump, &DA14990000024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000025, sizeof(A14990000025), &info, pump, &DA14990000025, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000026, sizeof(A14990000026), &info, pump, &DA14990000026, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000027, sizeof(A14990000027), &info, pump, &DA14990000027, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000028, sizeof(A14990000028), &info, pump, &DA14990000028, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000029, sizeof(A14990000029), &info, pump, &DA14990000029, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000030, sizeof(A14990000030), &info, pump, &DA14990000030, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000031, sizeof(A14990000031), &info, pump, &DA14990000031, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000032, sizeof(A14990000032), &info, pump, &DA14990000032, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000033, sizeof(A14990000033), &info, pump, &DA14990000033, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000034, sizeof(A14990000034), &info, pump, &DA14990000034, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000035, sizeof(A14990000035), &info, pump, &DA14990000035, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000036, sizeof(A14990000036), &info, pump, &DA14990000036, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000037, sizeof(A14990000037), &info, pump, &DA14990000037, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000038, sizeof(A14990000038), &info, pump, &DA14990000038, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000039, sizeof(A14990000039), &info, pump, &DA14990000039, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000040, sizeof(A14990000040), &info, pump, &DA14990000040, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000041, sizeof(A14990000041), &info, pump, &DA14990000041, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000042, sizeof(A14990000042), &info, pump, &DA14990000042, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000043, sizeof(A14990000043), &info, pump, &DA14990000043, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000044, sizeof(A14990000044), &info, pump, &DA14990000044, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000045, sizeof(A14990000045), &info, pump, &DA14990000045, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000046, sizeof(A14990000046), &info, pump, &DA14990000046, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000047, sizeof(A14990000047), &info, pump, &DA14990000047, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000048, sizeof(A14990000048), &info, pump, &DA14990000048, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000049, sizeof(A14990000049), &info, pump, &DA14990000049, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000050, sizeof(A14990000050), &info, pump, &DA14990000050, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000051, sizeof(A14990000051), &info, pump, &DA14990000051, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000052, sizeof(A14990000052), &info, pump, &DA14990000052, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000053, sizeof(A14990000053), &info, pump, &DA14990000053, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000054, sizeof(A14990000054), &info, pump, &DA14990000054, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000055, sizeof(A14990000055), &info, pump, &DA14990000055, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000056, sizeof(A14990000056), &info, pump, &DA14990000056, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000057, sizeof(A14990000057), &info, pump, &DA14990000057, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000058, sizeof(A14990000058), &info, pump, &DA14990000058, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000059, sizeof(A14990000059), &info, pump, &DA14990000059, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000060, sizeof(A14990000060), &info, pump, &DA14990000060, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000061, sizeof(A14990000061), &info, pump, &DA14990000061, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000062, sizeof(A14990000062), &info, pump, &DA14990000062, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000063, sizeof(A14990000063), &info, pump, &DA14990000063, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000064, sizeof(A14990000064), &info, pump, &DA14990000064, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000065, sizeof(A14990000065), &info, pump, &DA14990000065, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000066, sizeof(A14990000066), &info, pump, &DA14990000066, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000067, sizeof(A14990000067), &info, pump, &DA14990000067, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000068, sizeof(A14990000068), &info, pump, &DA14990000068, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000069, sizeof(A14990000069), &info, pump, &DA14990000069, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000070, sizeof(A14990000070), &info, pump, &DA14990000070, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000071, sizeof(A14990000071), &info, pump, &DA14990000071, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000072, sizeof(A14990000072), &info, pump, &DA14990000072, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000073, sizeof(A14990000073), &info, pump, &DA14990000073, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000074, sizeof(A14990000074), &info, pump, &DA14990000074, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000075, sizeof(A14990000075), &info, pump, &DA14990000075, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000076, sizeof(A14990000076), &info, pump, &DA14990000076, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000077, sizeof(A14990000077), &info, pump, &DA14990000077, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000078, sizeof(A14990000078), &info, pump, &DA14990000078, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000079, sizeof(A14990000079), &info, pump, &DA14990000079, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000080, sizeof(A14990000080), &info, pump, &DA14990000080, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000081, sizeof(A14990000081), &info, pump, &DA14990000081, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000082, sizeof(A14990000082), &info, pump, &DA14990000082, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000083, sizeof(A14990000083), &info, pump, &DA14990000083, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000084, sizeof(A14990000084), &info, pump, &DA14990000084, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000085, sizeof(A14990000085), &info, pump, &DA14990000085, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000086, sizeof(A14990000086), &info, pump, &DA14990000086, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000087, sizeof(A14990000087), &info, pump, &DA14990000087, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000088, sizeof(A14990000088), &info, pump, &DA14990000088, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000089, sizeof(A14990000089), &info, pump, &DA14990000089, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000090, sizeof(A14990000090), &info, pump, &DA14990000090, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000091, sizeof(A14990000091), &info, pump, &DA14990000091, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000092, sizeof(A14990000092), &info, pump, &DA14990000092, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000093, sizeof(A14990000093), &info, pump, &DA14990000093, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000094, sizeof(A14990000094), &info, pump, &DA14990000094, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000095, sizeof(A14990000095), &info, pump, &DA14990000095, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000096, sizeof(A14990000096), &info, pump, &DA14990000096, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000097, sizeof(A14990000097), &info, pump, &DA14990000097, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000098, sizeof(A14990000098), &info, pump, &DA14990000098, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000099, sizeof(A14990000099), &info, pump, &DA14990000099, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000100, sizeof(A14990000100), &info, pump, &DA14990000100, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000101, sizeof(A14990000101), &info, pump, &DA14990000101, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000102, sizeof(A14990000102), &info, pump, &DA14990000102, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000103, sizeof(A14990000103), &info, pump, &DA14990000103, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000104, sizeof(A14990000104), &info, pump, &DA14990000104, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000105, sizeof(A14990000105), &info, pump, &DA14990000105, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000106, sizeof(A14990000106), &info, pump, &DA14990000106, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000107, sizeof(A14990000107), &info, pump, &DA14990000107, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000108, sizeof(A14990000108), &info, pump, &DA14990000108, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000109, sizeof(A14990000109), &info, pump, &DA14990000109, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000110, sizeof(A14990000110), &info, pump, &DA14990000110, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000111, sizeof(A14990000111), &info, pump, &DA14990000111, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000112, sizeof(A14990000112), &info, pump, &DA14990000112, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000113, sizeof(A14990000113), &info, pump, &DA14990000113, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000114, sizeof(A14990000114), &info, pump, &DA14990000114, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000115, sizeof(A14990000115), &info, pump, &DA14990000115, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000116, sizeof(A14990000116), &info, pump, &DA14990000116, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000117, sizeof(A14990000117), &info, pump, &DA14990000117, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000118, sizeof(A14990000118), &info, pump, &DA14990000118, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000119, sizeof(A14990000119), &info, pump, &DA14990000119, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000120, sizeof(A14990000120), &info, pump, &DA14990000120, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000121, sizeof(A14990000121), &info, pump, &DA14990000121, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000122, sizeof(A14990000122), &info, pump, &DA14990000122, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000123, sizeof(A14990000123), &info, pump, &DA14990000123, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000124, sizeof(A14990000124), &info, pump, &DA14990000124, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000125, sizeof(A14990000125), &info, pump, &DA14990000125, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000126, sizeof(A14990000126), &info, pump, &DA14990000126, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000127, sizeof(A14990000127), &info, pump, &DA14990000127, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000128, sizeof(A14990000128), &info, pump, &DA14990000128, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000129, sizeof(A14990000129), &info, pump, &DA14990000129, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000130, sizeof(A14990000130), &info, pump, &DA14990000130, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000131, sizeof(A14990000131), &info, pump, &DA14990000131, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000132, sizeof(A14990000132), &info, pump, &DA14990000132, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000133, sizeof(A14990000133), &info, pump, &DA14990000133, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000134, sizeof(A14990000134), &info, pump, &DA14990000134, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000135, sizeof(A14990000135), &info, pump, &DA14990000135, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000136, sizeof(A14990000136), &info, pump, &DA14990000136, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000137, sizeof(A14990000137), &info, pump, &DA14990000137, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000138, sizeof(A14990000138), &info, pump, &DA14990000138, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000139, sizeof(A14990000139), &info, pump, &DA14990000139, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000140, sizeof(A14990000140), &info, pump, &DA14990000140, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000141, sizeof(A14990000141), &info, pump, &DA14990000141, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000142, sizeof(A14990000142), &info, pump, &DA14990000142, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000143, sizeof(A14990000143), &info, pump, &DA14990000143, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000144, sizeof(A14990000144), &info, pump, &DA14990000144, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000145, sizeof(A14990000145), &info, pump, &DA14990000145, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000146, sizeof(A14990000146), &info, pump, &DA14990000146, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000147, sizeof(A14990000147), &info, pump, &DA14990000147, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000148, sizeof(A14990000148), &info, pump, &DA14990000148, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000149, sizeof(A14990000149), &info, pump, &DA14990000149, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000150, sizeof(A14990000150), &info, pump, &DA14990000150, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000151, sizeof(A14990000151), &info, pump, &DA14990000151, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000152, sizeof(A14990000152), &info, pump, &DA14990000152, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000153, sizeof(A14990000153), &info, pump, &DA14990000153, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000154, sizeof(A14990000154), &info, pump, &DA14990000154, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000155, sizeof(A14990000155), &info, pump, &DA14990000155, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000156, sizeof(A14990000156), &info, pump, &DA14990000156, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000157, sizeof(A14990000157), &info, pump, &DA14990000157, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000158, sizeof(A14990000158), &info, pump, &DA14990000158, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000159, sizeof(A14990000159), &info, pump, &DA14990000159, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000160, sizeof(A14990000160), &info, pump, &DA14990000160, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000161, sizeof(A14990000161), &info, pump, &DA14990000161, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000162, sizeof(A14990000162), &info, pump, &DA14990000162, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000163, sizeof(A14990000163), &info, pump, &DA14990000163, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000164, sizeof(A14990000164), &info, pump, &DA14990000164, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000165, sizeof(A14990000165), &info, pump, &DA14990000165, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000166, sizeof(A14990000166), &info, pump, &DA14990000166, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000167, sizeof(A14990000167), &info, pump, &DA14990000167, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000168, sizeof(A14990000168), &info, pump, &DA14990000168, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000169, sizeof(A14990000169), &info, pump, &DA14990000169, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000170, sizeof(A14990000170), &info, pump, &DA14990000170, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000171, sizeof(A14990000171), &info, pump, &DA14990000171, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000172, sizeof(A14990000172), &info, pump, &DA14990000172, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000173, sizeof(A14990000173), &info, pump, &DA14990000173, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000174, sizeof(A14990000174), &info, pump, &DA14990000174, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000175, sizeof(A14990000175), &info, pump, &DA14990000175, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000176, sizeof(A14990000176), &info, pump, &DA14990000176, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000177, sizeof(A14990000177), &info, pump, &DA14990000177, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000178, sizeof(A14990000178), &info, pump, &DA14990000178, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000179, sizeof(A14990000179), &info, pump, &DA14990000179, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000180, sizeof(A14990000180), &info, pump, &DA14990000180, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000181, sizeof(A14990000181), &info, pump, &DA14990000181, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000182, sizeof(A14990000182), &info, pump, &DA14990000182, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000183, sizeof(A14990000183), &info, pump, &DA14990000183, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000184, sizeof(A14990000184), &info, pump, &DA14990000184, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000185, sizeof(A14990000185), &info, pump, &DA14990000185, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000186, sizeof(A14990000186), &info, pump, &DA14990000186, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000187, sizeof(A14990000187), &info, pump, &DA14990000187, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000188, sizeof(A14990000188), &info, pump, &DA14990000188, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000189, sizeof(A14990000189), &info, pump, &DA14990000189, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000190, sizeof(A14990000190), &info, pump, &DA14990000190, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000191, sizeof(A14990000191), &info, pump, &DA14990000191, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000192, sizeof(A14990000192), &info, pump, &DA14990000192, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000193, sizeof(A14990000193), &info, pump, &DA14990000193, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000194, sizeof(A14990000194), &info, pump, &DA14990000194, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000195, sizeof(A14990000195), &info, pump, &DA14990000195, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000196, sizeof(A14990000196), &info, pump, &DA14990000196, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000197, sizeof(A14990000197), &info, pump, &DA14990000197, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000198, sizeof(A14990000198), &info, pump, &DA14990000198, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000199, sizeof(A14990000199), &info, pump, &DA14990000199, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000200, sizeof(A14990000200), &info, pump, &DA14990000200, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000201, sizeof(A14990000201), &info, pump, &DA14990000201, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000202, sizeof(A14990000202), &info, pump, &DA14990000202, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000203, sizeof(A14990000203), &info, pump, &DA14990000203, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000204, sizeof(A14990000204), &info, pump, &DA14990000204, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000205, sizeof(A14990000205), &info, pump, &DA14990000205, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000206, sizeof(A14990000206), &info, pump, &DA14990000206, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000207, sizeof(A14990000207), &info, pump, &DA14990000207, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000208, sizeof(A14990000208), &info, pump, &DA14990000208, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000209, sizeof(A14990000209), &info, pump, &DA14990000209, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000210, sizeof(A14990000210), &info, pump, &DA14990000210, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000211, sizeof(A14990000211), &info, pump, &DA14990000211, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000212, sizeof(A14990000212), &info, pump, &DA14990000212, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000213, sizeof(A14990000213), &info, pump, &DA14990000213, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000214, sizeof(A14990000214), &info, pump, &DA14990000214, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000215, sizeof(A14990000215), &info, pump, &DA14990000215, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000216, sizeof(A14990000216), &info, pump, &DA14990000216, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000217, sizeof(A14990000217), &info, pump, &DA14990000217, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000218, sizeof(A14990000218), &info, pump, &DA14990000218, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000219, sizeof(A14990000219), &info, pump, &DA14990000219, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000220, sizeof(A14990000220), &info, pump, &DA14990000220, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000221, sizeof(A14990000221), &info, pump, &DA14990000221, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000222, sizeof(A14990000222), &info, pump, &DA14990000222, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000223, sizeof(A14990000223), &info, pump, &DA14990000223, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000224, sizeof(A14990000224), &info, pump, &DA14990000224, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000225, sizeof(A14990000225), &info, pump, &DA14990000225, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000226, sizeof(A14990000226), &info, pump, &DA14990000226, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000227, sizeof(A14990000227), &info, pump, &DA14990000227, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000228, sizeof(A14990000228), &info, pump, &DA14990000228, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000229, sizeof(A14990000229), &info, pump, &DA14990000229, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000230, sizeof(A14990000230), &info, pump, &DA14990000230, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000231, sizeof(A14990000231), &info, pump, &DA14990000231, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000232, sizeof(A14990000232), &info, pump, &DA14990000232, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000233, sizeof(A14990000233), &info, pump, &DA14990000233, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000234, sizeof(A14990000234), &info, pump, &DA14990000234, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000235, sizeof(A14990000235), &info, pump, &DA14990000235, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000236, sizeof(A14990000236), &info, pump, &DA14990000236, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000237, sizeof(A14990000237), &info, pump, &DA14990000237, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000238, sizeof(A14990000238), &info, pump, &DA14990000238, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000239, sizeof(A14990000239), &info, pump, &DA14990000239, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000240, sizeof(A14990000240), &info, pump, &DA14990000240, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000241, sizeof(A14990000241), &info, pump, &DA14990000241, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000242, sizeof(A14990000242), &info, pump, &DA14990000242, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000243, sizeof(A14990000243), &info, pump, &DA14990000243, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000244, sizeof(A14990000244), &info, pump, &DA14990000244, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000245, sizeof(A14990000245), &info, pump, &DA14990000245, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000246, sizeof(A14990000246), &info, pump, &DA14990000246, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000247, sizeof(A14990000247), &info, pump, &DA14990000247, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000248, sizeof(A14990000248), &info, pump, &DA14990000248, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000249, sizeof(A14990000249), &info, pump, &DA14990000249, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000250, sizeof(A14990000250), &info, pump, &DA14990000250, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000251, sizeof(A14990000251), &info, pump, &DA14990000251, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000252, sizeof(A14990000252), &info, pump, &DA14990000252, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000253, sizeof(A14990000253), &info, pump, &DA14990000253, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000254, sizeof(A14990000254), &info, pump, &DA14990000254, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000255, sizeof(A14990000255), &info, pump, &DA14990000255, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000256, sizeof(A14990000256), &info, pump, &DA14990000256, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000257, sizeof(A14990000257), &info, pump, &DA14990000257, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000258, sizeof(A14990000258), &info, pump, &DA14990000258, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000259, sizeof(A14990000259), &info, pump, &DA14990000259, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000260, sizeof(A14990000260), &info, pump, &DA14990000260, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000261, sizeof(A14990000261), &info, pump, &DA14990000261, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000262, sizeof(A14990000262), &info, pump, &DA14990000262, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000263, sizeof(A14990000263), &info, pump, &DA14990000263, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000264, sizeof(A14990000264), &info, pump, &DA14990000264, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000265, sizeof(A14990000265), &info, pump, &DA14990000265, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000266, sizeof(A14990000266), &info, pump, &DA14990000266, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000267, sizeof(A14990000267), &info, pump, &DA14990000267, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000268, sizeof(A14990000268), &info, pump, &DA14990000268, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000269, sizeof(A14990000269), &info, pump, &DA14990000269, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000270, sizeof(A14990000270), &info, pump, &DA14990000270, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000271, sizeof(A14990000271), &info, pump, &DA14990000271, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000272, sizeof(A14990000272), &info, pump, &DA14990000272, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000273, sizeof(A14990000273), &info, pump, &DA14990000273, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000274, sizeof(A14990000274), &info, pump, &DA14990000274, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000275, sizeof(A14990000275), &info, pump, &DA14990000275, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000276, sizeof(A14990000276), &info, pump, &DA14990000276, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000277, sizeof(A14990000277), &info, pump, &DA14990000277, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000278, sizeof(A14990000278), &info, pump, &DA14990000278, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000279, sizeof(A14990000279), &info, pump, &DA14990000279, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000280, sizeof(A14990000280), &info, pump, &DA14990000280, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000281, sizeof(A14990000281), &info, pump, &DA14990000281, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000282, sizeof(A14990000282), &info, pump, &DA14990000282, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000283, sizeof(A14990000283), &info, pump, &DA14990000283, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000284, sizeof(A14990000284), &info, pump, &DA14990000284, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000285, sizeof(A14990000285), &info, pump, &DA14990000285, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000286, sizeof(A14990000286), &info, pump, &DA14990000286, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000287, sizeof(A14990000287), &info, pump, &DA14990000287, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000288, sizeof(A14990000288), &info, pump, &DA14990000288, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000289, sizeof(A14990000289), &info, pump, &DA14990000289, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000290, sizeof(A14990000290), &info, pump, &DA14990000290, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000291, sizeof(A14990000291), &info, pump, &DA14990000291, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000292, sizeof(A14990000292), &info, pump, &DA14990000292, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000293, sizeof(A14990000293), &info, pump, &DA14990000293, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000294, sizeof(A14990000294), &info, pump, &DA14990000294, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000295, sizeof(A14990000295), &info, pump, &DA14990000295, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000296, sizeof(A14990000296), &info, pump, &DA14990000296, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000297, sizeof(A14990000297), &info, pump, &DA14990000297, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000298, sizeof(A14990000298), &info, pump, &DA14990000298, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000299, sizeof(A14990000299), &info, pump, &DA14990000299, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000300, sizeof(A14990000300), &info, pump, &DA14990000300, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000301, sizeof(A14990000301), &info, pump, &DA14990000301, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000302, sizeof(A14990000302), &info, pump, &DA14990000302, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000303, sizeof(A14990000303), &info, pump, &DA14990000303, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000304, sizeof(A14990000304), &info, pump, &DA14990000304, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000305, sizeof(A14990000305), &info, pump, &DA14990000305, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000306, sizeof(A14990000306), &info, pump, &DA14990000306, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000307, sizeof(A14990000307), &info, pump, &DA14990000307, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000308, sizeof(A14990000308), &info, pump, &DA14990000308, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000309, sizeof(A14990000309), &info, pump, &DA14990000309, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000310, sizeof(A14990000310), &info, pump, &DA14990000310, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000311, sizeof(A14990000311), &info, pump, &DA14990000311, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000312, sizeof(A14990000312), &info, pump, &DA14990000312, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000313, sizeof(A14990000313), &info, pump, &DA14990000313, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000314, sizeof(A14990000314), &info, pump, &DA14990000314, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000315, sizeof(A14990000315), &info, pump, &DA14990000315, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000316, sizeof(A14990000316), &info, pump, &DA14990000316, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000317, sizeof(A14990000317), &info, pump, &DA14990000317, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000318, sizeof(A14990000318), &info, pump, &DA14990000318, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000319, sizeof(A14990000319), &info, pump, &DA14990000319, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000320, sizeof(A14990000320), &info, pump, &DA14990000320, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000321, sizeof(A14990000321), &info, pump, &DA14990000321, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000322, sizeof(A14990000322), &info, pump, &DA14990000322, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000323, sizeof(A14990000323), &info, pump, &DA14990000323, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000324, sizeof(A14990000324), &info, pump, &DA14990000324, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000325, sizeof(A14990000325), &info, pump, &DA14990000325, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000326, sizeof(A14990000326), &info, pump, &DA14990000326, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000327, sizeof(A14990000327), &info, pump, &DA14990000327, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000328, sizeof(A14990000328), &info, pump, &DA14990000328, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000329, sizeof(A14990000329), &info, pump, &DA14990000329, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000330, sizeof(A14990000330), &info, pump, &DA14990000330, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000331, sizeof(A14990000331), &info, pump, &DA14990000331, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000332, sizeof(A14990000332), &info, pump, &DA14990000332, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000333, sizeof(A14990000333), &info, pump, &DA14990000333, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000334, sizeof(A14990000334), &info, pump, &DA14990000334, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000335, sizeof(A14990000335), &info, pump, &DA14990000335, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000336, sizeof(A14990000336), &info, pump, &DA14990000336, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000337, sizeof(A14990000337), &info, pump, &DA14990000337, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000338, sizeof(A14990000338), &info, pump, &DA14990000338, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000339, sizeof(A14990000339), &info, pump, &DA14990000339, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000340, sizeof(A14990000340), &info, pump, &DA14990000340, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000341, sizeof(A14990000341), &info, pump, &DA14990000341, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000342, sizeof(A14990000342), &info, pump, &DA14990000342, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000343, sizeof(A14990000343), &info, pump, &DA14990000343, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000344, sizeof(A14990000344), &info, pump, &DA14990000344, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000345, sizeof(A14990000345), &info, pump, &DA14990000345, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000346, sizeof(A14990000346), &info, pump, &DA14990000346, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000347, sizeof(A14990000347), &info, pump, &DA14990000347, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000348, sizeof(A14990000348), &info, pump, &DA14990000348, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000349, sizeof(A14990000349), &info, pump, &DA14990000349, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000350, sizeof(A14990000350), &info, pump, &DA14990000350, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000351, sizeof(A14990000351), &info, pump, &DA14990000351, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000352, sizeof(A14990000352), &info, pump, &DA14990000352, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000353, sizeof(A14990000353), &info, pump, &DA14990000353, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000354, sizeof(A14990000354), &info, pump, &DA14990000354, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000355, sizeof(A14990000355), &info, pump, &DA14990000355, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000356, sizeof(A14990000356), &info, pump, &DA14990000356, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000357, sizeof(A14990000357), &info, pump, &DA14990000357, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000358, sizeof(A14990000358), &info, pump, &DA14990000358, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000359, sizeof(A14990000359), &info, pump, &DA14990000359, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000360, sizeof(A14990000360), &info, pump, &DA14990000360, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000361, sizeof(A14990000361), &info, pump, &DA14990000361, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000362, sizeof(A14990000362), &info, pump, &DA14990000362, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000363, sizeof(A14990000363), &info, pump, &DA14990000363, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000364, sizeof(A14990000364), &info, pump, &DA14990000364, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000365, sizeof(A14990000365), &info, pump, &DA14990000365, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000366, sizeof(A14990000366), &info, pump, &DA14990000366, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000367, sizeof(A14990000367), &info, pump, &DA14990000367, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000368, sizeof(A14990000368), &info, pump, &DA14990000368, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000369, sizeof(A14990000369), &info, pump, &DA14990000369, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000370, sizeof(A14990000370), &info, pump, &DA14990000370, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000371, sizeof(A14990000371), &info, pump, &DA14990000371, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000372, sizeof(A14990000372), &info, pump, &DA14990000372, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000373, sizeof(A14990000373), &info, pump, &DA14990000373, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000374, sizeof(A14990000374), &info, pump, &DA14990000374, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000375, sizeof(A14990000375), &info, pump, &DA14990000375, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000376, sizeof(A14990000376), &info, pump, &DA14990000376, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000377, sizeof(A14990000377), &info, pump, &DA14990000377, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000378, sizeof(A14990000378), &info, pump, &DA14990000378, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000379, sizeof(A14990000379), &info, pump, &DA14990000379, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000380, sizeof(A14990000380), &info, pump, &DA14990000380, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000381, sizeof(A14990000381), &info, pump, &DA14990000381, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000382, sizeof(A14990000382), &info, pump, &DA14990000382, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000383, sizeof(A14990000383), &info, pump, &DA14990000383, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000384, sizeof(A14990000384), &info, pump, &DA14990000384, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000385, sizeof(A14990000385), &info, pump, &DA14990000385, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000386, sizeof(A14990000386), &info, pump, &DA14990000386, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000387, sizeof(A14990000387), &info, pump, &DA14990000387, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000388, sizeof(A14990000388), &info, pump, &DA14990000388, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000389, sizeof(A14990000389), &info, pump, &DA14990000389, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000390, sizeof(A14990000390), &info, pump, &DA14990000390, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000391, sizeof(A14990000391), &info, pump, &DA14990000391, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000392, sizeof(A14990000392), &info, pump, &DA14990000392, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000393, sizeof(A14990000393), &info, pump, &DA14990000393, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000394, sizeof(A14990000394), &info, pump, &DA14990000394, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000395, sizeof(A14990000395), &info, pump, &DA14990000395, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000396, sizeof(A14990000396), &info, pump, &DA14990000396, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000397, sizeof(A14990000397), &info, pump, &DA14990000397, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000398, sizeof(A14990000398), &info, pump, &DA14990000398, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000399, sizeof(A14990000399), &info, pump, &DA14990000399, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000400, sizeof(A14990000400), &info, pump, &DA14990000400, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000401, sizeof(A14990000401), &info, pump, &DA14990000401, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000402, sizeof(A14990000402), &info, pump, &DA14990000402, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000403, sizeof(A14990000403), &info, pump, &DA14990000403, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000404, sizeof(A14990000404), &info, pump, &DA14990000404, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000405, sizeof(A14990000405), &info, pump, &DA14990000405, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000406, sizeof(A14990000406), &info, pump, &DA14990000406, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000407, sizeof(A14990000407), &info, pump, &DA14990000407, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000408, sizeof(A14990000408), &info, pump, &DA14990000408, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000409, sizeof(A14990000409), &info, pump, &DA14990000409, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000410, sizeof(A14990000410), &info, pump, &DA14990000410, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000414, sizeof(A14990000414), &info, pump, &DA14990000414, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000415, sizeof(A14990000415), &info, pump, &DA14990000415, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000416, sizeof(A14990000416), &info, pump, &DA14990000416, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000417, sizeof(A14990000417), &info, pump, &DA14990000417, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000418, sizeof(A14990000418), &info, pump, &DA14990000418, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000419, sizeof(A14990000419), &info, pump, &DA14990000419, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000420, sizeof(A14990000420), &info, pump, &DA14990000420, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000421, sizeof(A14990000421), &info, pump, &DA14990000421, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000422, sizeof(A14990000422), &info, pump, &DA14990000422, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000423, sizeof(A14990000423), &info, pump, &DA14990000423, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000424, sizeof(A14990000424), &info, pump, &DA14990000424, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000425, sizeof(A14990000425), &info, pump, &DA14990000425, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000426, sizeof(A14990000426), &info, pump, &DA14990000426, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000427, sizeof(A14990000427), &info, pump, &DA14990000427, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000428, sizeof(A14990000428), &info, pump, &DA14990000428, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000429, sizeof(A14990000429), &info, pump, &DA14990000429, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000430, sizeof(A14990000430), &info, pump, &DA14990000430, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000431, sizeof(A14990000431), &info, pump, &DA14990000431, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000432, sizeof(A14990000432), &info, pump, &DA14990000432, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000433, sizeof(A14990000433), &info, pump, &DA14990000433, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000434, sizeof(A14990000434), &info, pump, &DA14990000434, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000435, sizeof(A14990000435), &info, pump, &DA14990000435, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000436, sizeof(A14990000436), &info, pump, &DA14990000436, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000437, sizeof(A14990000437), &info, pump, &DA14990000437, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000438, sizeof(A14990000438), &info, pump, &DA14990000438, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000439, sizeof(A14990000439), &info, pump, &DA14990000439, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000440, sizeof(A14990000440), &info, pump, &DA14990000440, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000441, sizeof(A14990000441), &info, pump, &DA14990000441, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000442, sizeof(A14990000442), &info, pump, &DA14990000442, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000443, sizeof(A14990000443), &info, pump, &DA14990000443, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000444, sizeof(A14990000444), &info, pump, &DA14990000444, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000445, sizeof(A14990000445), &info, pump, &DA14990000445, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000446, sizeof(A14990000446), &info, pump, &DA14990000446, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000447, sizeof(A14990000447), &info, pump, &DA14990000447, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000448, sizeof(A14990000448), &info, pump, &DA14990000448, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000449, sizeof(A14990000449), &info, pump, &DA14990000449, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000450, sizeof(A14990000450), &info, pump, &DA14990000450, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000451, sizeof(A14990000451), &info, pump, &DA14990000451, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000452, sizeof(A14990000452), &info, pump, &DA14990000452, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000453, sizeof(A14990000453), &info, pump, &DA14990000453, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000454, sizeof(A14990000454), &info, pump, &DA14990000454, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000455, sizeof(A14990000455), &info, pump, &DA14990000455, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000456, sizeof(A14990000456), &info, pump, &DA14990000456, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000457, sizeof(A14990000457), &info, pump, &DA14990000457, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000458, sizeof(A14990000458), &info, pump, &DA14990000458, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000459, sizeof(A14990000459), &info, pump, &DA14990000459, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000460, sizeof(A14990000460), &info, pump, &DA14990000460, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000461, sizeof(A14990000461), &info, pump, &DA14990000461, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000462, sizeof(A14990000462), &info, pump, &DA14990000462, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000463, sizeof(A14990000463), &info, pump, &DA14990000463, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000464, sizeof(A14990000464), &info, pump, &DA14990000464, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000465, sizeof(A14990000465), &info, pump, &DA14990000465, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000466, sizeof(A14990000466), &info, pump, &DA14990000466, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000467, sizeof(A14990000467), &info, pump, &DA14990000467, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000468, sizeof(A14990000468), &info, pump, &DA14990000468, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000469, sizeof(A14990000469), &info, pump, &DA14990000469, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000470, sizeof(A14990000470), &info, pump, &DA14990000470, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000471, sizeof(A14990000471), &info, pump, &DA14990000471, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000472, sizeof(A14990000472), &info, pump, &DA14990000472, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000473, sizeof(A14990000473), &info, pump, &DA14990000473, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000474, sizeof(A14990000474), &info, pump, &DA14990000474, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000475, sizeof(A14990000475), &info, pump, &DA14990000475, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000476, sizeof(A14990000476), &info, pump, &DA14990000476, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000477, sizeof(A14990000477), &info, pump, &DA14990000477, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000478, sizeof(A14990000478), &info, pump, &DA14990000478, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000479, sizeof(A14990000479), &info, pump, &DA14990000479, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000480, sizeof(A14990000480), &info, pump, &DA14990000480, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000481, sizeof(A14990000481), &info, pump, &DA14990000481, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000482, sizeof(A14990000482), &info, pump, &DA14990000482, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000483, sizeof(A14990000483), &info, pump, &DA14990000483, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000484, sizeof(A14990000484), &info, pump, &DA14990000484, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000485, sizeof(A14990000485), &info, pump, &DA14990000485, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000486, sizeof(A14990000486), &info, pump, &DA14990000486, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000487, sizeof(A14990000487), &info, pump, &DA14990000487, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000488, sizeof(A14990000488), &info, pump, &DA14990000488, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000489, sizeof(A14990000489), &info, pump, &DA14990000489, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000490, sizeof(A14990000490), &info, pump, &DA14990000490, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000491, sizeof(A14990000491), &info, pump, &DA14990000491, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A14990000492, sizeof(A14990000492), &info, pump, &DA14990000492, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15010010001, sizeof(A15010010001), &info, pump, &DA15010010001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15010010002, sizeof(A15010010002), &info, pump, &DA15010010002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15010010003, sizeof(A15010010003), &info, pump, &DA15010010003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15010010005, sizeof(A15010010005), &info, pump, &DA15010010005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15010010007, sizeof(A15010010007), &info, pump, &DA15010010007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15010010010, sizeof(A15010010010), &info, pump, &DA15010010010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15010010011, sizeof(A15010010011), &info, pump, &DA15010010011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15010010012, sizeof(A15010010012), &info, pump, &DA15010010012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15010010014, sizeof(A15010010014), &info, pump, &DA15010010014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15010010017, sizeof(A15010010017), &info, pump, &DA15010010017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15010010018, sizeof(A15010010018), &info, pump, &DA15010010018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15010040001, sizeof(A15010040001), &info, pump, &DA15010040001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15010040003, sizeof(A15010040003), &info, pump, &DA15010040003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15010040004, sizeof(A15010040004), &info, pump, &DA15010040004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15010040005, sizeof(A15010040005), &info, pump, &DA15010040005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030010003, sizeof(A15030010003), &info, pump, &DA15030010003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030010005, sizeof(A15030010005), &info, pump, &DA15030010005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030010006, sizeof(A15030010006), &info, pump, &DA15030010006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030010015, sizeof(A15030010015), &info, pump, &DA15030010015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030010020, sizeof(A15030010020), &info, pump, &DA15030010020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030040004, sizeof(A15030040004), &info, pump, &DA15030040004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030040008, sizeof(A15030040008), &info, pump, &DA15030040008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030040009, sizeof(A15030040009), &info, pump, &DA15030040009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030050010, sizeof(A15030050010), &info, pump, &DA15030050010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15030050015, sizeof(A15030050015), &info, pump, &DA15030050015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010002, sizeof(A15040010002), &info, pump, &DA15040010002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010004, sizeof(A15040010004), &info, pump, &DA15040010004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010005, sizeof(A15040010005), &info, pump, &DA15040010005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010006, sizeof(A15040010006), &info, pump, &DA15040010006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010010, sizeof(A15040010010), &info, pump, &DA15040010010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010011, sizeof(A15040010011), &info, pump, &DA15040010011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010013, sizeof(A15040010013), &info, pump, &DA15040010013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010018, sizeof(A15040010018), &info, pump, &DA15040010018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040010020, sizeof(A15040010020), &info, pump, &DA15040010020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15040040006, sizeof(A15040040006), &info, pump, &DA15040040006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050100002, sizeof(A15050100002), &info, pump, &DA15050100002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050100005, sizeof(A15050100005), &info, pump, &DA15050100005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050100010, sizeof(A15050100010), &info, pump, &DA15050100010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050100012, sizeof(A15050100012), &info, pump, &DA15050100012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050100015, sizeof(A15050100015), &info, pump, &DA15050100015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050100017, sizeof(A15050100017), &info, pump, &DA15050100017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050100018, sizeof(A15050100018), &info, pump, &DA15050100018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050100020, sizeof(A15050100020), &info, pump, &DA15050100020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050100021, sizeof(A15050100021), &info, pump, &DA15050100021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050100055, sizeof(A15050100055), &info, pump, &DA15050100055, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050100056, sizeof(A15050100056), &info, pump, &DA15050100056, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050100057, sizeof(A15050100057), &info, pump, &DA15050100057, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101001, sizeof(A15050101001), &info, pump, &DA15050101001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101002, sizeof(A15050101002), &info, pump, &DA15050101002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101003, sizeof(A15050101003), &info, pump, &DA15050101003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101004, sizeof(A15050101004), &info, pump, &DA15050101004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101005, sizeof(A15050101005), &info, pump, &DA15050101005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101006, sizeof(A15050101006), &info, pump, &DA15050101006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101007, sizeof(A15050101007), &info, pump, &DA15050101007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101008, sizeof(A15050101008), &info, pump, &DA15050101008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101009, sizeof(A15050101009), &info, pump, &DA15050101009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101010, sizeof(A15050101010), &info, pump, &DA15050101010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101011, sizeof(A15050101011), &info, pump, &DA15050101011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101012, sizeof(A15050101012), &info, pump, &DA15050101012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101013, sizeof(A15050101013), &info, pump, &DA15050101013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101014, sizeof(A15050101014), &info, pump, &DA15050101014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101015, sizeof(A15050101015), &info, pump, &DA15050101015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101016, sizeof(A15050101016), &info, pump, &DA15050101016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101017, sizeof(A15050101017), &info, pump, &DA15050101017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101018, sizeof(A15050101018), &info, pump, &DA15050101018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101019, sizeof(A15050101019), &info, pump, &DA15050101019, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101020, sizeof(A15050101020), &info, pump, &DA15050101020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101021, sizeof(A15050101021), &info, pump, &DA15050101021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050101022, sizeof(A15050101022), &info, pump, &DA15050101022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050200013, sizeof(A15050200013), &info, pump, &DA15050200013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050200014, sizeof(A15050200014), &info, pump, &DA15050200014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050201001, sizeof(A15050201001), &info, pump, &DA15050201001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050201002, sizeof(A15050201002), &info, pump, &DA15050201002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050201003, sizeof(A15050201003), &info, pump, &DA15050201003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050201004, sizeof(A15050201004), &info, pump, &DA15050201004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050201005, sizeof(A15050201005), &info, pump, &DA15050201005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050201006, sizeof(A15050201006), &info, pump, &DA15050201006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050201007, sizeof(A15050201007), &info, pump, &DA15050201007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050201008, sizeof(A15050201008), &info, pump, &DA15050201008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050201009, sizeof(A15050201009), &info, pump, &DA15050201009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050201010, sizeof(A15050201010), &info, pump, &DA15050201010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050201011, sizeof(A15050201011), &info, pump, &DA15050201011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050201012, sizeof(A15050201012), &info, pump, &DA15050201012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050201013, sizeof(A15050201013), &info, pump, &DA15050201013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050300002, sizeof(A15050300002), &info, pump, &DA15050300002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050300003, sizeof(A15050300003), &info, pump, &DA15050300003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050300004, sizeof(A15050300004), &info, pump, &DA15050300004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050300006, sizeof(A15050300006), &info, pump, &DA15050300006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050300007, sizeof(A15050300007), &info, pump, &DA15050300007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050300009, sizeof(A15050300009), &info, pump, &DA15050300009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050300010, sizeof(A15050300010), &info, pump, &DA15050300010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050300012, sizeof(A15050300012), &info, pump, &DA15050300012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050300016, sizeof(A15050300016), &info, pump, &DA15050300016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050300018, sizeof(A15050300018), &info, pump, &DA15050300018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050300023, sizeof(A15050300023), &info, pump, &DA15050300023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050300024, sizeof(A15050300024), &info, pump, &DA15050300024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050300027, sizeof(A15050300027), &info, pump, &DA15050300027, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050300028, sizeof(A15050300028), &info, pump, &DA15050300028, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050300030, sizeof(A15050300030), &info, pump, &DA15050300030, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050300034, sizeof(A15050300034), &info, pump, &DA15050300034, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050300035, sizeof(A15050300035), &info, pump, &DA15050300035, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050300036, sizeof(A15050300036), &info, pump, &DA15050300036, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301001, sizeof(A15050301001), &info, pump, &DA15050301001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301002, sizeof(A15050301002), &info, pump, &DA15050301002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301003, sizeof(A15050301003), &info, pump, &DA15050301003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301004, sizeof(A15050301004), &info, pump, &DA15050301004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301005, sizeof(A15050301005), &info, pump, &DA15050301005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301006, sizeof(A15050301006), &info, pump, &DA15050301006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301007, sizeof(A15050301007), &info, pump, &DA15050301007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301008, sizeof(A15050301008), &info, pump, &DA15050301008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301009, sizeof(A15050301009), &info, pump, &DA15050301009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301010, sizeof(A15050301010), &info, pump, &DA15050301010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301011, sizeof(A15050301011), &info, pump, &DA15050301011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301012, sizeof(A15050301012), &info, pump, &DA15050301012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301013, sizeof(A15050301013), &info, pump, &DA15050301013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301014, sizeof(A15050301014), &info, pump, &DA15050301014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301015, sizeof(A15050301015), &info, pump, &DA15050301015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301016, sizeof(A15050301016), &info, pump, &DA15050301016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301017, sizeof(A15050301017), &info, pump, &DA15050301017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301018, sizeof(A15050301018), &info, pump, &DA15050301018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301019, sizeof(A15050301019), &info, pump, &DA15050301019, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301020, sizeof(A15050301020), &info, pump, &DA15050301020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301021, sizeof(A15050301021), &info, pump, &DA15050301021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301023, sizeof(A15050301023), &info, pump, &DA15050301023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301024, sizeof(A15050301024), &info, pump, &DA15050301024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301025, sizeof(A15050301025), &info, pump, &DA15050301025, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301026, sizeof(A15050301026), &info, pump, &DA15050301026, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301027, sizeof(A15050301027), &info, pump, &DA15050301027, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301028, sizeof(A15050301028), &info, pump, &DA15050301028, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301029, sizeof(A15050301029), &info, pump, &DA15050301029, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301030, sizeof(A15050301030), &info, pump, &DA15050301030, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301031, sizeof(A15050301031), &info, pump, &DA15050301031, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301032, sizeof(A15050301032), &info, pump, &DA15050301032, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050301033, sizeof(A15050301033), &info, pump, &DA15050301033, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050401001, sizeof(A15050401001), &info, pump, &DA15050401001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050401002, sizeof(A15050401002), &info, pump, &DA15050401002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050401004, sizeof(A15050401004), &info, pump, &DA15050401004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050401005, sizeof(A15050401005), &info, pump, &DA15050401005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050401006, sizeof(A15050401006), &info, pump, &DA15050401006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050401007, sizeof(A15050401007), &info, pump, &DA15050401007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050401008, sizeof(A15050401008), &info, pump, &DA15050401008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050401009, sizeof(A15050401009), &info, pump, &DA15050401009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050401010, sizeof(A15050401010), &info, pump, &DA15050401010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050401011, sizeof(A15050401011), &info, pump, &DA15050401011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050401012, sizeof(A15050401012), &info, pump, &DA15050401012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050401013, sizeof(A15050401013), &info, pump, &DA15050401013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050401014, sizeof(A15050401014), &info, pump, &DA15050401014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050401015, sizeof(A15050401015), &info, pump, &DA15050401015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050401016, sizeof(A15050401016), &info, pump, &DA15050401016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050401017, sizeof(A15050401017), &info, pump, &DA15050401017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050401018, sizeof(A15050401018), &info, pump, &DA15050401018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050500014, sizeof(A15050500014), &info, pump, &DA15050500014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050501001, sizeof(A15050501001), &info, pump, &DA15050501001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050501002, sizeof(A15050501002), &info, pump, &DA15050501002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050501003, sizeof(A15050501003), &info, pump, &DA15050501003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050501004, sizeof(A15050501004), &info, pump, &DA15050501004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050501005, sizeof(A15050501005), &info, pump, &DA15050501005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050501006, sizeof(A15050501006), &info, pump, &DA15050501006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050501007, sizeof(A15050501007), &info, pump, &DA15050501007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050501008, sizeof(A15050501008), &info, pump, &DA15050501008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050501009, sizeof(A15050501009), &info, pump, &DA15050501009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050501010, sizeof(A15050501010), &info, pump, &DA15050501010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050501011, sizeof(A15050501011), &info, pump, &DA15050501011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050501012, sizeof(A15050501012), &info, pump, &DA15050501012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050501013, sizeof(A15050501013), &info, pump, &DA15050501013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050501014, sizeof(A15050501014), &info, pump, &DA15050501014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050600001, sizeof(A15050600001), &info, pump, &DA15050600001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050600002, sizeof(A15050600002), &info, pump, &DA15050600002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050600003, sizeof(A15050600003), &info, pump, &DA15050600003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050600004, sizeof(A15050600004), &info, pump, &DA15050600004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050600005, sizeof(A15050600005), &info, pump, &DA15050600005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050600006, sizeof(A15050600006), &info, pump, &DA15050600006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050600007, sizeof(A15050600007), &info, pump, &DA15050600007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050601001, sizeof(A15050601001), &info, pump, &DA15050601001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050601002, sizeof(A15050601002), &info, pump, &DA15050601002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050601003, sizeof(A15050601003), &info, pump, &DA15050601003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050601004, sizeof(A15050601004), &info, pump, &DA15050601004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050601005, sizeof(A15050601005), &info, pump, &DA15050601005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050601006, sizeof(A15050601006), &info, pump, &DA15050601006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050601007, sizeof(A15050601007), &info, pump, &DA15050601007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050700001, sizeof(A15050700001), &info, pump, &DA15050700001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15050951001, sizeof(A15050951001), &info, pump, &DA15050951001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15059900002, sizeof(A15059900002), &info, pump, &DA15059900002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15059900003, sizeof(A15059900003), &info, pump, &DA15059900003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15059900007, sizeof(A15059900007), &info, pump, &DA15059900007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15059900008, sizeof(A15059900008), &info, pump, &DA15059900008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15059900009, sizeof(A15059900009), &info, pump, &DA15059900009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15059900010, sizeof(A15059900010), &info, pump, &DA15059900010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15059900011, sizeof(A15059900011), &info, pump, &DA15059900011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15059900012, sizeof(A15059900012), &info, pump, &DA15059900012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15059900013, sizeof(A15059900013), &info, pump, &DA15059900013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15059900014, sizeof(A15059900014), &info, pump, &DA15059900014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15059901001, sizeof(A15059901001), &info, pump, &DA15059901001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15059901002, sizeof(A15059901002), &info, pump, &DA15059901002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15059901003, sizeof(A15059901003), &info, pump, &DA15059901003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15059901004, sizeof(A15059901004), &info, pump, &DA15059901004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15059901005, sizeof(A15059901005), &info, pump, &DA15059901005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15059901006, sizeof(A15059901006), &info, pump, &DA15059901006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15059901007, sizeof(A15059901007), &info, pump, &DA15059901007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060010005, sizeof(A15060010005), &info, pump, &DA15060010005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060010011, sizeof(A15060010011), &info, pump, &DA15060010011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15060080012, sizeof(A15060080012), &info, pump, &DA15060080012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15070010003, sizeof(A15070010003), &info, pump, &DA15070010003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15070010004, sizeof(A15070010004), &info, pump, &DA15070010004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080040006, sizeof(A15080040006), &info, pump, &DA15080040006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050005, sizeof(A15080050005), &info, pump, &DA15080050005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050028, sizeof(A15080050028), &info, pump, &DA15080050028, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050029, sizeof(A15080050029), &info, pump, &DA15080050029, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050125, sizeof(A15080050125), &info, pump, &DA15080050125, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050141, sizeof(A15080050141), &info, pump, &DA15080050141, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050145, sizeof(A15080050145), &info, pump, &DA15080050145, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050146, sizeof(A15080050146), &info, pump, &DA15080050146, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050147, sizeof(A15080050147), &info, pump, &DA15080050147, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050165, sizeof(A15080050165), &info, pump, &DA15080050165, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050166, sizeof(A15080050166), &info, pump, &DA15080050166, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050167, sizeof(A15080050167), &info, pump, &DA15080050167, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050168, sizeof(A15080050168), &info, pump, &DA15080050168, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050169, sizeof(A15080050169), &info, pump, &DA15080050169, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050170, sizeof(A15080050170), &info, pump, &DA15080050170, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050171, sizeof(A15080050171), &info, pump, &DA15080050171, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050172, sizeof(A15080050172), &info, pump, &DA15080050172, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050173, sizeof(A15080050173), &info, pump, &DA15080050173, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050174, sizeof(A15080050174), &info, pump, &DA15080050174, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050175, sizeof(A15080050175), &info, pump, &DA15080050175, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050176, sizeof(A15080050176), &info, pump, &DA15080050176, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050177, sizeof(A15080050177), &info, pump, &DA15080050177, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050178, sizeof(A15080050178), &info, pump, &DA15080050178, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050179, sizeof(A15080050179), &info, pump, &DA15080050179, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050180, sizeof(A15080050180), &info, pump, &DA15080050180, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050181, sizeof(A15080050181), &info, pump, &DA15080050181, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050182, sizeof(A15080050182), &info, pump, &DA15080050182, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050183, sizeof(A15080050183), &info, pump, &DA15080050183, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050184, sizeof(A15080050184), &info, pump, &DA15080050184, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050185, sizeof(A15080050185), &info, pump, &DA15080050185, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050186, sizeof(A15080050186), &info, pump, &DA15080050186, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050187, sizeof(A15080050187), &info, pump, &DA15080050187, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050188, sizeof(A15080050188), &info, pump, &DA15080050188, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050189, sizeof(A15080050189), &info, pump, &DA15080050189, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050190, sizeof(A15080050190), &info, pump, &DA15080050190, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050191, sizeof(A15080050191), &info, pump, &DA15080050191, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050192, sizeof(A15080050192), &info, pump, &DA15080050192, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050193, sizeof(A15080050193), &info, pump, &DA15080050193, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050194, sizeof(A15080050194), &info, pump, &DA15080050194, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050195, sizeof(A15080050195), &info, pump, &DA15080050195, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050196, sizeof(A15080050196), &info, pump, &DA15080050196, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050197, sizeof(A15080050197), &info, pump, &DA15080050197, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050198, sizeof(A15080050198), &info, pump, &DA15080050198, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050199, sizeof(A15080050199), &info, pump, &DA15080050199, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050200, sizeof(A15080050200), &info, pump, &DA15080050200, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050202, sizeof(A15080050202), &info, pump, &DA15080050202, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050203, sizeof(A15080050203), &info, pump, &DA15080050203, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050204, sizeof(A15080050204), &info, pump, &DA15080050204, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050205, sizeof(A15080050205), &info, pump, &DA15080050205, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050206, sizeof(A15080050206), &info, pump, &DA15080050206, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050207, sizeof(A15080050207), &info, pump, &DA15080050207, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050208, sizeof(A15080050208), &info, pump, &DA15080050208, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050209, sizeof(A15080050209), &info, pump, &DA15080050209, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050210, sizeof(A15080050210), &info, pump, &DA15080050210, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050211, sizeof(A15080050211), &info, pump, &DA15080050211, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050212, sizeof(A15080050212), &info, pump, &DA15080050212, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050213, sizeof(A15080050213), &info, pump, &DA15080050213, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050214, sizeof(A15080050214), &info, pump, &DA15080050214, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050215, sizeof(A15080050215), &info, pump, &DA15080050215, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050216, sizeof(A15080050216), &info, pump, &DA15080050216, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050217, sizeof(A15080050217), &info, pump, &DA15080050217, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050218, sizeof(A15080050218), &info, pump, &DA15080050218, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050219, sizeof(A15080050219), &info, pump, &DA15080050219, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050220, sizeof(A15080050220), &info, pump, &DA15080050220, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050221, sizeof(A15080050221), &info, pump, &DA15080050221, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050222, sizeof(A15080050222), &info, pump, &DA15080050222, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050223, sizeof(A15080050223), &info, pump, &DA15080050223, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050224, sizeof(A15080050224), &info, pump, &DA15080050224, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050225, sizeof(A15080050225), &info, pump, &DA15080050225, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050226, sizeof(A15080050226), &info, pump, &DA15080050226, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050227, sizeof(A15080050227), &info, pump, &DA15080050227, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050228, sizeof(A15080050228), &info, pump, &DA15080050228, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050229, sizeof(A15080050229), &info, pump, &DA15080050229, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050230, sizeof(A15080050230), &info, pump, &DA15080050230, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050231, sizeof(A15080050231), &info, pump, &DA15080050231, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050232, sizeof(A15080050232), &info, pump, &DA15080050232, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050233, sizeof(A15080050233), &info, pump, &DA15080050233, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050234, sizeof(A15080050234), &info, pump, &DA15080050234, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050235, sizeof(A15080050235), &info, pump, &DA15080050235, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050236, sizeof(A15080050236), &info, pump, &DA15080050236, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050237, sizeof(A15080050237), &info, pump, &DA15080050237, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050238, sizeof(A15080050238), &info, pump, &DA15080050238, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050239, sizeof(A15080050239), &info, pump, &DA15080050239, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050240, sizeof(A15080050240), &info, pump, &DA15080050240, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050241, sizeof(A15080050241), &info, pump, &DA15080050241, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050242, sizeof(A15080050242), &info, pump, &DA15080050242, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15080050243, sizeof(A15080050243), &info, pump, &DA15080050243, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010001, sizeof(A15090010001), &info, pump, &DA15090010001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010002, sizeof(A15090010002), &info, pump, &DA15090010002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010003, sizeof(A15090010003), &info, pump, &DA15090010003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010004, sizeof(A15090010004), &info, pump, &DA15090010004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010005, sizeof(A15090010005), &info, pump, &DA15090010005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010006, sizeof(A15090010006), &info, pump, &DA15090010006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010007, sizeof(A15090010007), &info, pump, &DA15090010007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010008, sizeof(A15090010008), &info, pump, &DA15090010008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010009, sizeof(A15090010009), &info, pump, &DA15090010009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010010, sizeof(A15090010010), &info, pump, &DA15090010010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010011, sizeof(A15090010011), &info, pump, &DA15090010011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010012, sizeof(A15090010012), &info, pump, &DA15090010012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010013, sizeof(A15090010013), &info, pump, &DA15090010013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010014, sizeof(A15090010014), &info, pump, &DA15090010014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010015, sizeof(A15090010015), &info, pump, &DA15090010015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010016, sizeof(A15090010016), &info, pump, &DA15090010016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010017, sizeof(A15090010017), &info, pump, &DA15090010017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010018, sizeof(A15090010018), &info, pump, &DA15090010018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010019, sizeof(A15090010019), &info, pump, &DA15090010019, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010020, sizeof(A15090010020), &info, pump, &DA15090010020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010021, sizeof(A15090010021), &info, pump, &DA15090010021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010022, sizeof(A15090010022), &info, pump, &DA15090010022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010023, sizeof(A15090010023), &info, pump, &DA15090010023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010025, sizeof(A15090010025), &info, pump, &DA15090010025, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010027, sizeof(A15090010027), &info, pump, &DA15090010027, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010028, sizeof(A15090010028), &info, pump, &DA15090010028, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010029, sizeof(A15090010029), &info, pump, &DA15090010029, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010030, sizeof(A15090010030), &info, pump, &DA15090010030, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010031, sizeof(A15090010031), &info, pump, &DA15090010031, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010032, sizeof(A15090010032), &info, pump, &DA15090010032, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010033, sizeof(A15090010033), &info, pump, &DA15090010033, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010034, sizeof(A15090010034), &info, pump, &DA15090010034, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010035, sizeof(A15090010035), &info, pump, &DA15090010035, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010036, sizeof(A15090010036), &info, pump, &DA15090010036, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010037, sizeof(A15090010037), &info, pump, &DA15090010037, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010038, sizeof(A15090010038), &info, pump, &DA15090010038, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010039, sizeof(A15090010039), &info, pump, &DA15090010039, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010042, sizeof(A15090010042), &info, pump, &DA15090010042, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010043, sizeof(A15090010043), &info, pump, &DA15090010043, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010044, sizeof(A15090010044), &info, pump, &DA15090010044, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010045, sizeof(A15090010045), &info, pump, &DA15090010045, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010046, sizeof(A15090010046), &info, pump, &DA15090010046, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010047, sizeof(A15090010047), &info, pump, &DA15090010047, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010048, sizeof(A15090010048), &info, pump, &DA15090010048, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010049, sizeof(A15090010049), &info, pump, &DA15090010049, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010050, sizeof(A15090010050), &info, pump, &DA15090010050, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010051, sizeof(A15090010051), &info, pump, &DA15090010051, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010052, sizeof(A15090010052), &info, pump, &DA15090010052, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010053, sizeof(A15090010053), &info, pump, &DA15090010053, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010054, sizeof(A15090010054), &info, pump, &DA15090010054, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010055, sizeof(A15090010055), &info, pump, &DA15090010055, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010056, sizeof(A15090010056), &info, pump, &DA15090010056, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010057, sizeof(A15090010057), &info, pump, &DA15090010057, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010058, sizeof(A15090010058), &info, pump, &DA15090010058, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010066, sizeof(A15090010066), &info, pump, &DA15090010066, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010067, sizeof(A15090010067), &info, pump, &DA15090010067, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010068, sizeof(A15090010068), &info, pump, &DA15090010068, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010072, sizeof(A15090010072), &info, pump, &DA15090010072, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010073, sizeof(A15090010073), &info, pump, &DA15090010073, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010074, sizeof(A15090010074), &info, pump, &DA15090010074, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010078, sizeof(A15090010078), &info, pump, &DA15090010078, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090010079, sizeof(A15090010079), &info, pump, &DA15090010079, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910018, sizeof(A15090910018), &info, pump, &DA15090910018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910020, sizeof(A15090910020), &info, pump, &DA15090910020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910021, sizeof(A15090910021), &info, pump, &DA15090910021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910024, sizeof(A15090910024), &info, pump, &DA15090910024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910025, sizeof(A15090910025), &info, pump, &DA15090910025, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910026, sizeof(A15090910026), &info, pump, &DA15090910026, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910029, sizeof(A15090910029), &info, pump, &DA15090910029, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910030, sizeof(A15090910030), &info, pump, &DA15090910030, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910031, sizeof(A15090910031), &info, pump, &DA15090910031, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910032, sizeof(A15090910032), &info, pump, &DA15090910032, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910033, sizeof(A15090910033), &info, pump, &DA15090910033, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910034, sizeof(A15090910034), &info, pump, &DA15090910034, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910035, sizeof(A15090910035), &info, pump, &DA15090910035, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910036, sizeof(A15090910036), &info, pump, &DA15090910036, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910037, sizeof(A15090910037), &info, pump, &DA15090910037, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910038, sizeof(A15090910038), &info, pump, &DA15090910038, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910039, sizeof(A15090910039), &info, pump, &DA15090910039, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910040, sizeof(A15090910040), &info, pump, &DA15090910040, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910041, sizeof(A15090910041), &info, pump, &DA15090910041, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910042, sizeof(A15090910042), &info, pump, &DA15090910042, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910044, sizeof(A15090910044), &info, pump, &DA15090910044, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910045, sizeof(A15090910045), &info, pump, &DA15090910045, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910046, sizeof(A15090910046), &info, pump, &DA15090910046, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910047, sizeof(A15090910047), &info, pump, &DA15090910047, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910050, sizeof(A15090910050), &info, pump, &DA15090910050, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910051, sizeof(A15090910051), &info, pump, &DA15090910051, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910053, sizeof(A15090910053), &info, pump, &DA15090910053, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910054, sizeof(A15090910054), &info, pump, &DA15090910054, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910055, sizeof(A15090910055), &info, pump, &DA15090910055, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910058, sizeof(A15090910058), &info, pump, &DA15090910058, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910059, sizeof(A15090910059), &info, pump, &DA15090910059, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910060, sizeof(A15090910060), &info, pump, &DA15090910060, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910062, sizeof(A15090910062), &info, pump, &DA15090910062, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910063, sizeof(A15090910063), &info, pump, &DA15090910063, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910064, sizeof(A15090910064), &info, pump, &DA15090910064, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910065, sizeof(A15090910065), &info, pump, &DA15090910065, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910066, sizeof(A15090910066), &info, pump, &DA15090910066, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910067, sizeof(A15090910067), &info, pump, &DA15090910067, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910068, sizeof(A15090910068), &info, pump, &DA15090910068, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910069, sizeof(A15090910069), &info, pump, &DA15090910069, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910070, sizeof(A15090910070), &info, pump, &DA15090910070, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910071, sizeof(A15090910071), &info, pump, &DA15090910071, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910072, sizeof(A15090910072), &info, pump, &DA15090910072, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910073, sizeof(A15090910073), &info, pump, &DA15090910073, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910074, sizeof(A15090910074), &info, pump, &DA15090910074, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910075, sizeof(A15090910075), &info, pump, &DA15090910075, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910076, sizeof(A15090910076), &info, pump, &DA15090910076, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910077, sizeof(A15090910077), &info, pump, &DA15090910077, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910078, sizeof(A15090910078), &info, pump, &DA15090910078, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910079, sizeof(A15090910079), &info, pump, &DA15090910079, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910080, sizeof(A15090910080), &info, pump, &DA15090910080, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910081, sizeof(A15090910081), &info, pump, &DA15090910081, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910082, sizeof(A15090910082), &info, pump, &DA15090910082, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910083, sizeof(A15090910083), &info, pump, &DA15090910083, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910084, sizeof(A15090910084), &info, pump, &DA15090910084, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910085, sizeof(A15090910085), &info, pump, &DA15090910085, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910086, sizeof(A15090910086), &info, pump, &DA15090910086, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910087, sizeof(A15090910087), &info, pump, &DA15090910087, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910088, sizeof(A15090910088), &info, pump, &DA15090910088, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910089, sizeof(A15090910089), &info, pump, &DA15090910089, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910090, sizeof(A15090910090), &info, pump, &DA15090910090, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910091, sizeof(A15090910091), &info, pump, &DA15090910091, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910092, sizeof(A15090910092), &info, pump, &DA15090910092, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910093, sizeof(A15090910093), &info, pump, &DA15090910093, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910094, sizeof(A15090910094), &info, pump, &DA15090910094, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910095, sizeof(A15090910095), &info, pump, &DA15090910095, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910096, sizeof(A15090910096), &info, pump, &DA15090910096, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910097, sizeof(A15090910097), &info, pump, &DA15090910097, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910098, sizeof(A15090910098), &info, pump, &DA15090910098, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910099, sizeof(A15090910099), &info, pump, &DA15090910099, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910100, sizeof(A15090910100), &info, pump, &DA15090910100, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910101, sizeof(A15090910101), &info, pump, &DA15090910101, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910102, sizeof(A15090910102), &info, pump, &DA15090910102, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910103, sizeof(A15090910103), &info, pump, &DA15090910103, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910104, sizeof(A15090910104), &info, pump, &DA15090910104, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910105, sizeof(A15090910105), &info, pump, &DA15090910105, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910106, sizeof(A15090910106), &info, pump, &DA15090910106, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910107, sizeof(A15090910107), &info, pump, &DA15090910107, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910108, sizeof(A15090910108), &info, pump, &DA15090910108, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910109, sizeof(A15090910109), &info, pump, &DA15090910109, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910110, sizeof(A15090910110), &info, pump, &DA15090910110, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910111, sizeof(A15090910111), &info, pump, &DA15090910111, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910112, sizeof(A15090910112), &info, pump, &DA15090910112, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910113, sizeof(A15090910113), &info, pump, &DA15090910113, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910114, sizeof(A15090910114), &info, pump, &DA15090910114, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910115, sizeof(A15090910115), &info, pump, &DA15090910115, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910116, sizeof(A15090910116), &info, pump, &DA15090910116, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910117, sizeof(A15090910117), &info, pump, &DA15090910117, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910118, sizeof(A15090910118), &info, pump, &DA15090910118, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910119, sizeof(A15090910119), &info, pump, &DA15090910119, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910120, sizeof(A15090910120), &info, pump, &DA15090910120, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910121, sizeof(A15090910121), &info, pump, &DA15090910121, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910122, sizeof(A15090910122), &info, pump, &DA15090910122, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910123, sizeof(A15090910123), &info, pump, &DA15090910123, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910124, sizeof(A15090910124), &info, pump, &DA15090910124, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910125, sizeof(A15090910125), &info, pump, &DA15090910125, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910126, sizeof(A15090910126), &info, pump, &DA15090910126, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910127, sizeof(A15090910127), &info, pump, &DA15090910127, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910128, sizeof(A15090910128), &info, pump, &DA15090910128, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910129, sizeof(A15090910129), &info, pump, &DA15090910129, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910131, sizeof(A15090910131), &info, pump, &DA15090910131, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910132, sizeof(A15090910132), &info, pump, &DA15090910132, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910133, sizeof(A15090910133), &info, pump, &DA15090910133, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910134, sizeof(A15090910134), &info, pump, &DA15090910134, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910135, sizeof(A15090910135), &info, pump, &DA15090910135, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910136, sizeof(A15090910136), &info, pump, &DA15090910136, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910137, sizeof(A15090910137), &info, pump, &DA15090910137, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910138, sizeof(A15090910138), &info, pump, &DA15090910138, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910139, sizeof(A15090910139), &info, pump, &DA15090910139, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910140, sizeof(A15090910140), &info, pump, &DA15090910140, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910141, sizeof(A15090910141), &info, pump, &DA15090910141, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910142, sizeof(A15090910142), &info, pump, &DA15090910142, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910143, sizeof(A15090910143), &info, pump, &DA15090910143, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910144, sizeof(A15090910144), &info, pump, &DA15090910144, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910146, sizeof(A15090910146), &info, pump, &DA15090910146, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910147, sizeof(A15090910147), &info, pump, &DA15090910147, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910148, sizeof(A15090910148), &info, pump, &DA15090910148, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910149, sizeof(A15090910149), &info, pump, &DA15090910149, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910150, sizeof(A15090910150), &info, pump, &DA15090910150, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910151, sizeof(A15090910151), &info, pump, &DA15090910151, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910152, sizeof(A15090910152), &info, pump, &DA15090910152, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910153, sizeof(A15090910153), &info, pump, &DA15090910153, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910154, sizeof(A15090910154), &info, pump, &DA15090910154, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910156, sizeof(A15090910156), &info, pump, &DA15090910156, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910157, sizeof(A15090910157), &info, pump, &DA15090910157, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910158, sizeof(A15090910158), &info, pump, &DA15090910158, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910159, sizeof(A15090910159), &info, pump, &DA15090910159, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910160, sizeof(A15090910160), &info, pump, &DA15090910160, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910161, sizeof(A15090910161), &info, pump, &DA15090910161, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910162, sizeof(A15090910162), &info, pump, &DA15090910162, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910163, sizeof(A15090910163), &info, pump, &DA15090910163, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910164, sizeof(A15090910164), &info, pump, &DA15090910164, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910165, sizeof(A15090910165), &info, pump, &DA15090910165, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910166, sizeof(A15090910166), &info, pump, &DA15090910166, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910167, sizeof(A15090910167), &info, pump, &DA15090910167, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910168, sizeof(A15090910168), &info, pump, &DA15090910168, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910169, sizeof(A15090910169), &info, pump, &DA15090910169, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910170, sizeof(A15090910170), &info, pump, &DA15090910170, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910171, sizeof(A15090910171), &info, pump, &DA15090910171, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910172, sizeof(A15090910172), &info, pump, &DA15090910172, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910173, sizeof(A15090910173), &info, pump, &DA15090910173, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910174, sizeof(A15090910174), &info, pump, &DA15090910174, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910175, sizeof(A15090910175), &info, pump, &DA15090910175, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910176, sizeof(A15090910176), &info, pump, &DA15090910176, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910177, sizeof(A15090910177), &info, pump, &DA15090910177, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910178, sizeof(A15090910178), &info, pump, &DA15090910178, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910179, sizeof(A15090910179), &info, pump, &DA15090910179, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910180, sizeof(A15090910180), &info, pump, &DA15090910180, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910181, sizeof(A15090910181), &info, pump, &DA15090910181, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910182, sizeof(A15090910182), &info, pump, &DA15090910182, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910183, sizeof(A15090910183), &info, pump, &DA15090910183, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910184, sizeof(A15090910184), &info, pump, &DA15090910184, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910185, sizeof(A15090910185), &info, pump, &DA15090910185, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910186, sizeof(A15090910186), &info, pump, &DA15090910186, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910187, sizeof(A15090910187), &info, pump, &DA15090910187, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910188, sizeof(A15090910188), &info, pump, &DA15090910188, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910189, sizeof(A15090910189), &info, pump, &DA15090910189, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910190, sizeof(A15090910190), &info, pump, &DA15090910190, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910191, sizeof(A15090910191), &info, pump, &DA15090910191, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910192, sizeof(A15090910192), &info, pump, &DA15090910192, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910193, sizeof(A15090910193), &info, pump, &DA15090910193, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910194, sizeof(A15090910194), &info, pump, &DA15090910194, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910195, sizeof(A15090910195), &info, pump, &DA15090910195, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910197, sizeof(A15090910197), &info, pump, &DA15090910197, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910198, sizeof(A15090910198), &info, pump, &DA15090910198, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910199, sizeof(A15090910199), &info, pump, &DA15090910199, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910200, sizeof(A15090910200), &info, pump, &DA15090910200, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910201, sizeof(A15090910201), &info, pump, &DA15090910201, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910202, sizeof(A15090910202), &info, pump, &DA15090910202, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910203, sizeof(A15090910203), &info, pump, &DA15090910203, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910204, sizeof(A15090910204), &info, pump, &DA15090910204, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910205, sizeof(A15090910205), &info, pump, &DA15090910205, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910206, sizeof(A15090910206), &info, pump, &DA15090910206, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910207, sizeof(A15090910207), &info, pump, &DA15090910207, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910208, sizeof(A15090910208), &info, pump, &DA15090910208, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910209, sizeof(A15090910209), &info, pump, &DA15090910209, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910210, sizeof(A15090910210), &info, pump, &DA15090910210, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910211, sizeof(A15090910211), &info, pump, &DA15090910211, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910212, sizeof(A15090910212), &info, pump, &DA15090910212, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910213, sizeof(A15090910213), &info, pump, &DA15090910213, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910214, sizeof(A15090910214), &info, pump, &DA15090910214, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910215, sizeof(A15090910215), &info, pump, &DA15090910215, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910216, sizeof(A15090910216), &info, pump, &DA15090910216, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910217, sizeof(A15090910217), &info, pump, &DA15090910217, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910218, sizeof(A15090910218), &info, pump, &DA15090910218, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910219, sizeof(A15090910219), &info, pump, &DA15090910219, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910220, sizeof(A15090910220), &info, pump, &DA15090910220, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910221, sizeof(A15090910221), &info, pump, &DA15090910221, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910222, sizeof(A15090910222), &info, pump, &DA15090910222, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910223, sizeof(A15090910223), &info, pump, &DA15090910223, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910224, sizeof(A15090910224), &info, pump, &DA15090910224, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910225, sizeof(A15090910225), &info, pump, &DA15090910225, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910226, sizeof(A15090910226), &info, pump, &DA15090910226, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910227, sizeof(A15090910227), &info, pump, &DA15090910227, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910228, sizeof(A15090910228), &info, pump, &DA15090910228, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910229, sizeof(A15090910229), &info, pump, &DA15090910229, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910230, sizeof(A15090910230), &info, pump, &DA15090910230, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910231, sizeof(A15090910231), &info, pump, &DA15090910231, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910232, sizeof(A15090910232), &info, pump, &DA15090910232, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910233, sizeof(A15090910233), &info, pump, &DA15090910233, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910234, sizeof(A15090910234), &info, pump, &DA15090910234, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910235, sizeof(A15090910235), &info, pump, &DA15090910235, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910236, sizeof(A15090910236), &info, pump, &DA15090910236, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910237, sizeof(A15090910237), &info, pump, &DA15090910237, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910238, sizeof(A15090910238), &info, pump, &DA15090910238, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910239, sizeof(A15090910239), &info, pump, &DA15090910239, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910240, sizeof(A15090910240), &info, pump, &DA15090910240, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910241, sizeof(A15090910241), &info, pump, &DA15090910241, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910242, sizeof(A15090910242), &info, pump, &DA15090910242, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910243, sizeof(A15090910243), &info, pump, &DA15090910243, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910244, sizeof(A15090910244), &info, pump, &DA15090910244, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910245, sizeof(A15090910245), &info, pump, &DA15090910245, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910246, sizeof(A15090910246), &info, pump, &DA15090910246, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910247, sizeof(A15090910247), &info, pump, &DA15090910247, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910248, sizeof(A15090910248), &info, pump, &DA15090910248, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910249, sizeof(A15090910249), &info, pump, &DA15090910249, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910250, sizeof(A15090910250), &info, pump, &DA15090910250, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910252, sizeof(A15090910252), &info, pump, &DA15090910252, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910253, sizeof(A15090910253), &info, pump, &DA15090910253, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910254, sizeof(A15090910254), &info, pump, &DA15090910254, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910255, sizeof(A15090910255), &info, pump, &DA15090910255, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910256, sizeof(A15090910256), &info, pump, &DA15090910256, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910257, sizeof(A15090910257), &info, pump, &DA15090910257, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910258, sizeof(A15090910258), &info, pump, &DA15090910258, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910259, sizeof(A15090910259), &info, pump, &DA15090910259, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910260, sizeof(A15090910260), &info, pump, &DA15090910260, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910261, sizeof(A15090910261), &info, pump, &DA15090910261, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910262, sizeof(A15090910262), &info, pump, &DA15090910262, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910263, sizeof(A15090910263), &info, pump, &DA15090910263, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910264, sizeof(A15090910264), &info, pump, &DA15090910264, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910265, sizeof(A15090910265), &info, pump, &DA15090910265, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910266, sizeof(A15090910266), &info, pump, &DA15090910266, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910267, sizeof(A15090910267), &info, pump, &DA15090910267, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910268, sizeof(A15090910268), &info, pump, &DA15090910268, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910270, sizeof(A15090910270), &info, pump, &DA15090910270, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910271, sizeof(A15090910271), &info, pump, &DA15090910271, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910272, sizeof(A15090910272), &info, pump, &DA15090910272, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910273, sizeof(A15090910273), &info, pump, &DA15090910273, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910274, sizeof(A15090910274), &info, pump, &DA15090910274, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910275, sizeof(A15090910275), &info, pump, &DA15090910275, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910276, sizeof(A15090910276), &info, pump, &DA15090910276, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910277, sizeof(A15090910277), &info, pump, &DA15090910277, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910278, sizeof(A15090910278), &info, pump, &DA15090910278, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910279, sizeof(A15090910279), &info, pump, &DA15090910279, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910280, sizeof(A15090910280), &info, pump, &DA15090910280, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910281, sizeof(A15090910281), &info, pump, &DA15090910281, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910282, sizeof(A15090910282), &info, pump, &DA15090910282, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910283, sizeof(A15090910283), &info, pump, &DA15090910283, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910284, sizeof(A15090910284), &info, pump, &DA15090910284, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910288, sizeof(A15090910288), &info, pump, &DA15090910288, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910289, sizeof(A15090910289), &info, pump, &DA15090910289, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910290, sizeof(A15090910290), &info, pump, &DA15090910290, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910291, sizeof(A15090910291), &info, pump, &DA15090910291, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910292, sizeof(A15090910292), &info, pump, &DA15090910292, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910293, sizeof(A15090910293), &info, pump, &DA15090910293, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910294, sizeof(A15090910294), &info, pump, &DA15090910294, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910295, sizeof(A15090910295), &info, pump, &DA15090910295, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910296, sizeof(A15090910296), &info, pump, &DA15090910296, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910297, sizeof(A15090910297), &info, pump, &DA15090910297, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910298, sizeof(A15090910298), &info, pump, &DA15090910298, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910299, sizeof(A15090910299), &info, pump, &DA15090910299, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910300, sizeof(A15090910300), &info, pump, &DA15090910300, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910301, sizeof(A15090910301), &info, pump, &DA15090910301, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910302, sizeof(A15090910302), &info, pump, &DA15090910302, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910303, sizeof(A15090910303), &info, pump, &DA15090910303, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910304, sizeof(A15090910304), &info, pump, &DA15090910304, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910305, sizeof(A15090910305), &info, pump, &DA15090910305, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910306, sizeof(A15090910306), &info, pump, &DA15090910306, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910307, sizeof(A15090910307), &info, pump, &DA15090910307, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910308, sizeof(A15090910308), &info, pump, &DA15090910308, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910309, sizeof(A15090910309), &info, pump, &DA15090910309, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910310, sizeof(A15090910310), &info, pump, &DA15090910310, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910311, sizeof(A15090910311), &info, pump, &DA15090910311, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910312, sizeof(A15090910312), &info, pump, &DA15090910312, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910313, sizeof(A15090910313), &info, pump, &DA15090910313, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910314, sizeof(A15090910314), &info, pump, &DA15090910314, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910315, sizeof(A15090910315), &info, pump, &DA15090910315, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910316, sizeof(A15090910316), &info, pump, &DA15090910316, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910317, sizeof(A15090910317), &info, pump, &DA15090910317, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910318, sizeof(A15090910318), &info, pump, &DA15090910318, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910319, sizeof(A15090910319), &info, pump, &DA15090910319, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910320, sizeof(A15090910320), &info, pump, &DA15090910320, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910321, sizeof(A15090910321), &info, pump, &DA15090910321, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910322, sizeof(A15090910322), &info, pump, &DA15090910322, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910323, sizeof(A15090910323), &info, pump, &DA15090910323, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910324, sizeof(A15090910324), &info, pump, &DA15090910324, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910325, sizeof(A15090910325), &info, pump, &DA15090910325, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910326, sizeof(A15090910326), &info, pump, &DA15090910326, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910327, sizeof(A15090910327), &info, pump, &DA15090910327, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910328, sizeof(A15090910328), &info, pump, &DA15090910328, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910329, sizeof(A15090910329), &info, pump, &DA15090910329, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910330, sizeof(A15090910330), &info, pump, &DA15090910330, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910331, sizeof(A15090910331), &info, pump, &DA15090910331, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090910332, sizeof(A15090910332), &info, pump, &DA15090910332, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990001, sizeof(A15090990001), &info, pump, &DA15090990001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990002, sizeof(A15090990002), &info, pump, &DA15090990002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990003, sizeof(A15090990003), &info, pump, &DA15090990003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990004, sizeof(A15090990004), &info, pump, &DA15090990004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990005, sizeof(A15090990005), &info, pump, &DA15090990005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990006, sizeof(A15090990006), &info, pump, &DA15090990006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990007, sizeof(A15090990007), &info, pump, &DA15090990007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990008, sizeof(A15090990008), &info, pump, &DA15090990008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990009, sizeof(A15090990009), &info, pump, &DA15090990009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990010, sizeof(A15090990010), &info, pump, &DA15090990010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990011, sizeof(A15090990011), &info, pump, &DA15090990011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990012, sizeof(A15090990012), &info, pump, &DA15090990012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990013, sizeof(A15090990013), &info, pump, &DA15090990013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990014, sizeof(A15090990014), &info, pump, &DA15090990014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990015, sizeof(A15090990015), &info, pump, &DA15090990015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990017, sizeof(A15090990017), &info, pump, &DA15090990017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990018, sizeof(A15090990018), &info, pump, &DA15090990018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990019, sizeof(A15090990019), &info, pump, &DA15090990019, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990020, sizeof(A15090990020), &info, pump, &DA15090990020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990021, sizeof(A15090990021), &info, pump, &DA15090990021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990022, sizeof(A15090990022), &info, pump, &DA15090990022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15090990023, sizeof(A15090990023), &info, pump, &DA15090990023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15100040002, sizeof(A15100040002), &info, pump, &DA15100040002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15100040003, sizeof(A15100040003), &info, pump, &DA15100040003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15100040004, sizeof(A15100040004), &info, pump, &DA15100040004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15100040005, sizeof(A15100040005), &info, pump, &DA15100040005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15110010001, sizeof(A15110010001), &info, pump, &DA15110010001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15110010002, sizeof(A15110010002), &info, pump, &DA15110010002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15110010003, sizeof(A15110010003), &info, pump, &DA15110010003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15110400010, sizeof(A15110400010), &info, pump, &DA15110400010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15110400011, sizeof(A15110400011), &info, pump, &DA15110400011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15110400012, sizeof(A15110400012), &info, pump, &DA15110400012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15110400013, sizeof(A15110400013), &info, pump, &DA15110400013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15110400014, sizeof(A15110400014), &info, pump, &DA15110400014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15110400015, sizeof(A15110400015), &info, pump, &DA15110400015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15110400050, sizeof(A15110400050), &info, pump, &DA15110400050, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15110400051, sizeof(A15110400051), &info, pump, &DA15110400051, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15110400052, sizeof(A15110400052), &info, pump, &DA15110400052, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000001, sizeof(A15200000001), &info, pump, &DA15200000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000002, sizeof(A15200000002), &info, pump, &DA15200000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000003, sizeof(A15200000003), &info, pump, &DA15200000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000004, sizeof(A15200000004), &info, pump, &DA15200000004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000005, sizeof(A15200000005), &info, pump, &DA15200000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000006, sizeof(A15200000006), &info, pump, &DA15200000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000007, sizeof(A15200000007), &info, pump, &DA15200000007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000008, sizeof(A15200000008), &info, pump, &DA15200000008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000009, sizeof(A15200000009), &info, pump, &DA15200000009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000010, sizeof(A15200000010), &info, pump, &DA15200000010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000011, sizeof(A15200000011), &info, pump, &DA15200000011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000012, sizeof(A15200000012), &info, pump, &DA15200000012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000013, sizeof(A15200000013), &info, pump, &DA15200000013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000014, sizeof(A15200000014), &info, pump, &DA15200000014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000015, sizeof(A15200000015), &info, pump, &DA15200000015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000016, sizeof(A15200000016), &info, pump, &DA15200000016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000017, sizeof(A15200000017), &info, pump, &DA15200000017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000018, sizeof(A15200000018), &info, pump, &DA15200000018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000019, sizeof(A15200000019), &info, pump, &DA15200000019, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000020, sizeof(A15200000020), &info, pump, &DA15200000020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000021, sizeof(A15200000021), &info, pump, &DA15200000021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000022, sizeof(A15200000022), &info, pump, &DA15200000022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000023, sizeof(A15200000023), &info, pump, &DA15200000023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000024, sizeof(A15200000024), &info, pump, &DA15200000024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000025, sizeof(A15200000025), &info, pump, &DA15200000025, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000026, sizeof(A15200000026), &info, pump, &DA15200000026, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000027, sizeof(A15200000027), &info, pump, &DA15200000027, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000028, sizeof(A15200000028), &info, pump, &DA15200000028, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000029, sizeof(A15200000029), &info, pump, &DA15200000029, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000033, sizeof(A15200000033), &info, pump, &DA15200000033, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000035, sizeof(A15200000035), &info, pump, &DA15200000035, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000036, sizeof(A15200000036), &info, pump, &DA15200000036, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000037, sizeof(A15200000037), &info, pump, &DA15200000037, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000038, sizeof(A15200000038), &info, pump, &DA15200000038, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000039, sizeof(A15200000039), &info, pump, &DA15200000039, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000040, sizeof(A15200000040), &info, pump, &DA15200000040, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000041, sizeof(A15200000041), &info, pump, &DA15200000041, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000042, sizeof(A15200000042), &info, pump, &DA15200000042, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000043, sizeof(A15200000043), &info, pump, &DA15200000043, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000045, sizeof(A15200000045), &info, pump, &DA15200000045, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000046, sizeof(A15200000046), &info, pump, &DA15200000046, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000047, sizeof(A15200000047), &info, pump, &DA15200000047, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000050, sizeof(A15200000050), &info, pump, &DA15200000050, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000051, sizeof(A15200000051), &info, pump, &DA15200000051, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000052, sizeof(A15200000052), &info, pump, &DA15200000052, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000053, sizeof(A15200000053), &info, pump, &DA15200000053, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000054, sizeof(A15200000054), &info, pump, &DA15200000054, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000055, sizeof(A15200000055), &info, pump, &DA15200000055, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000056, sizeof(A15200000056), &info, pump, &DA15200000056, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000057, sizeof(A15200000057), &info, pump, &DA15200000057, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000060, sizeof(A15200000060), &info, pump, &DA15200000060, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000062, sizeof(A15200000062), &info, pump, &DA15200000062, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000063, sizeof(A15200000063), &info, pump, &DA15200000063, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000064, sizeof(A15200000064), &info, pump, &DA15200000064, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000065, sizeof(A15200000065), &info, pump, &DA15200000065, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000066, sizeof(A15200000066), &info, pump, &DA15200000066, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000067, sizeof(A15200000067), &info, pump, &DA15200000067, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000079, sizeof(A15200000079), &info, pump, &DA15200000079, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000080, sizeof(A15200000080), &info, pump, &DA15200000080, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000081, sizeof(A15200000081), &info, pump, &DA15200000081, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000082, sizeof(A15200000082), &info, pump, &DA15200000082, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000083, sizeof(A15200000083), &info, pump, &DA15200000083, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000084, sizeof(A15200000084), &info, pump, &DA15200000084, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000085, sizeof(A15200000085), &info, pump, &DA15200000085, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000086, sizeof(A15200000086), &info, pump, &DA15200000086, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000087, sizeof(A15200000087), &info, pump, &DA15200000087, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000088, sizeof(A15200000088), &info, pump, &DA15200000088, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000089, sizeof(A15200000089), &info, pump, &DA15200000089, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000090, sizeof(A15200000090), &info, pump, &DA15200000090, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000091, sizeof(A15200000091), &info, pump, &DA15200000091, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000092, sizeof(A15200000092), &info, pump, &DA15200000092, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000093, sizeof(A15200000093), &info, pump, &DA15200000093, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000094, sizeof(A15200000094), &info, pump, &DA15200000094, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000095, sizeof(A15200000095), &info, pump, &DA15200000095, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000096, sizeof(A15200000096), &info, pump, &DA15200000096, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000097, sizeof(A15200000097), &info, pump, &DA15200000097, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000098, sizeof(A15200000098), &info, pump, &DA15200000098, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000099, sizeof(A15200000099), &info, pump, &DA15200000099, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000100, sizeof(A15200000100), &info, pump, &DA15200000100, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000101, sizeof(A15200000101), &info, pump, &DA15200000101, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000102, sizeof(A15200000102), &info, pump, &DA15200000102, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000103, sizeof(A15200000103), &info, pump, &DA15200000103, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000104, sizeof(A15200000104), &info, pump, &DA15200000104, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000105, sizeof(A15200000105), &info, pump, &DA15200000105, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000106, sizeof(A15200000106), &info, pump, &DA15200000106, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000107, sizeof(A15200000107), &info, pump, &DA15200000107, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000108, sizeof(A15200000108), &info, pump, &DA15200000108, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000109, sizeof(A15200000109), &info, pump, &DA15200000109, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000110, sizeof(A15200000110), &info, pump, &DA15200000110, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000111, sizeof(A15200000111), &info, pump, &DA15200000111, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000112, sizeof(A15200000112), &info, pump, &DA15200000112, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000113, sizeof(A15200000113), &info, pump, &DA15200000113, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000114, sizeof(A15200000114), &info, pump, &DA15200000114, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000115, sizeof(A15200000115), &info, pump, &DA15200000115, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000116, sizeof(A15200000116), &info, pump, &DA15200000116, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000117, sizeof(A15200000117), &info, pump, &DA15200000117, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000118, sizeof(A15200000118), &info, pump, &DA15200000118, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000119, sizeof(A15200000119), &info, pump, &DA15200000119, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000120, sizeof(A15200000120), &info, pump, &DA15200000120, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000121, sizeof(A15200000121), &info, pump, &DA15200000121, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000122, sizeof(A15200000122), &info, pump, &DA15200000122, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000123, sizeof(A15200000123), &info, pump, &DA15200000123, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000124, sizeof(A15200000124), &info, pump, &DA15200000124, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000125, sizeof(A15200000125), &info, pump, &DA15200000125, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000126, sizeof(A15200000126), &info, pump, &DA15200000126, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000127, sizeof(A15200000127), &info, pump, &DA15200000127, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000128, sizeof(A15200000128), &info, pump, &DA15200000128, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000129, sizeof(A15200000129), &info, pump, &DA15200000129, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000130, sizeof(A15200000130), &info, pump, &DA15200000130, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000131, sizeof(A15200000131), &info, pump, &DA15200000131, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000132, sizeof(A15200000132), &info, pump, &DA15200000132, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000133, sizeof(A15200000133), &info, pump, &DA15200000133, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000134, sizeof(A15200000134), &info, pump, &DA15200000134, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000135, sizeof(A15200000135), &info, pump, &DA15200000135, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000136, sizeof(A15200000136), &info, pump, &DA15200000136, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000137, sizeof(A15200000137), &info, pump, &DA15200000137, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000138, sizeof(A15200000138), &info, pump, &DA15200000138, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000139, sizeof(A15200000139), &info, pump, &DA15200000139, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000140, sizeof(A15200000140), &info, pump, &DA15200000140, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000141, sizeof(A15200000141), &info, pump, &DA15200000141, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000142, sizeof(A15200000142), &info, pump, &DA15200000142, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000143, sizeof(A15200000143), &info, pump, &DA15200000143, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000144, sizeof(A15200000144), &info, pump, &DA15200000144, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000145, sizeof(A15200000145), &info, pump, &DA15200000145, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000146, sizeof(A15200000146), &info, pump, &DA15200000146, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000147, sizeof(A15200000147), &info, pump, &DA15200000147, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000148, sizeof(A15200000148), &info, pump, &DA15200000148, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000149, sizeof(A15200000149), &info, pump, &DA15200000149, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000150, sizeof(A15200000150), &info, pump, &DA15200000150, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000151, sizeof(A15200000151), &info, pump, &DA15200000151, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000152, sizeof(A15200000152), &info, pump, &DA15200000152, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000153, sizeof(A15200000153), &info, pump, &DA15200000153, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000154, sizeof(A15200000154), &info, pump, &DA15200000154, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000155, sizeof(A15200000155), &info, pump, &DA15200000155, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000156, sizeof(A15200000156), &info, pump, &DA15200000156, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000157, sizeof(A15200000157), &info, pump, &DA15200000157, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000158, sizeof(A15200000158), &info, pump, &DA15200000158, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000159, sizeof(A15200000159), &info, pump, &DA15200000159, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000160, sizeof(A15200000160), &info, pump, &DA15200000160, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000161, sizeof(A15200000161), &info, pump, &DA15200000161, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000162, sizeof(A15200000162), &info, pump, &DA15200000162, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000163, sizeof(A15200000163), &info, pump, &DA15200000163, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000164, sizeof(A15200000164), &info, pump, &DA15200000164, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000165, sizeof(A15200000165), &info, pump, &DA15200000165, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000166, sizeof(A15200000166), &info, pump, &DA15200000166, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000167, sizeof(A15200000167), &info, pump, &DA15200000167, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000168, sizeof(A15200000168), &info, pump, &DA15200000168, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000171, sizeof(A15200000171), &info, pump, &DA15200000171, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000174, sizeof(A15200000174), &info, pump, &DA15200000174, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000175, sizeof(A15200000175), &info, pump, &DA15200000175, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000176, sizeof(A15200000176), &info, pump, &DA15200000176, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000177, sizeof(A15200000177), &info, pump, &DA15200000177, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000178, sizeof(A15200000178), &info, pump, &DA15200000178, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000179, sizeof(A15200000179), &info, pump, &DA15200000179, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000180, sizeof(A15200000180), &info, pump, &DA15200000180, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000181, sizeof(A15200000181), &info, pump, &DA15200000181, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000183, sizeof(A15200000183), &info, pump, &DA15200000183, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000184, sizeof(A15200000184), &info, pump, &DA15200000184, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000185, sizeof(A15200000185), &info, pump, &DA15200000185, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000186, sizeof(A15200000186), &info, pump, &DA15200000186, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000187, sizeof(A15200000187), &info, pump, &DA15200000187, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000188, sizeof(A15200000188), &info, pump, &DA15200000188, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000189, sizeof(A15200000189), &info, pump, &DA15200000189, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000190, sizeof(A15200000190), &info, pump, &DA15200000190, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000191, sizeof(A15200000191), &info, pump, &DA15200000191, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000192, sizeof(A15200000192), &info, pump, &DA15200000192, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000193, sizeof(A15200000193), &info, pump, &DA15200000193, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000194, sizeof(A15200000194), &info, pump, &DA15200000194, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000195, sizeof(A15200000195), &info, pump, &DA15200000195, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000196, sizeof(A15200000196), &info, pump, &DA15200000196, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000197, sizeof(A15200000197), &info, pump, &DA15200000197, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000198, sizeof(A15200000198), &info, pump, &DA15200000198, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000200, sizeof(A15200000200), &info, pump, &DA15200000200, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000201, sizeof(A15200000201), &info, pump, &DA15200000201, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000205, sizeof(A15200000205), &info, pump, &DA15200000205, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000206, sizeof(A15200000206), &info, pump, &DA15200000206, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000207, sizeof(A15200000207), &info, pump, &DA15200000207, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000209, sizeof(A15200000209), &info, pump, &DA15200000209, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000212, sizeof(A15200000212), &info, pump, &DA15200000212, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000213, sizeof(A15200000213), &info, pump, &DA15200000213, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000217, sizeof(A15200000217), &info, pump, &DA15200000217, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000218, sizeof(A15200000218), &info, pump, &DA15200000218, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000219, sizeof(A15200000219), &info, pump, &DA15200000219, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000220, sizeof(A15200000220), &info, pump, &DA15200000220, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000221, sizeof(A15200000221), &info, pump, &DA15200000221, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000222, sizeof(A15200000222), &info, pump, &DA15200000222, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000223, sizeof(A15200000223), &info, pump, &DA15200000223, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000224, sizeof(A15200000224), &info, pump, &DA15200000224, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000225, sizeof(A15200000225), &info, pump, &DA15200000225, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000226, sizeof(A15200000226), &info, pump, &DA15200000226, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000227, sizeof(A15200000227), &info, pump, &DA15200000227, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000228, sizeof(A15200000228), &info, pump, &DA15200000228, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000229, sizeof(A15200000229), &info, pump, &DA15200000229, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000230, sizeof(A15200000230), &info, pump, &DA15200000230, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000231, sizeof(A15200000231), &info, pump, &DA15200000231, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000232, sizeof(A15200000232), &info, pump, &DA15200000232, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000233, sizeof(A15200000233), &info, pump, &DA15200000233, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000234, sizeof(A15200000234), &info, pump, &DA15200000234, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000235, sizeof(A15200000235), &info, pump, &DA15200000235, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000236, sizeof(A15200000236), &info, pump, &DA15200000236, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000237, sizeof(A15200000237), &info, pump, &DA15200000237, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000238, sizeof(A15200000238), &info, pump, &DA15200000238, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000239, sizeof(A15200000239), &info, pump, &DA15200000239, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000240, sizeof(A15200000240), &info, pump, &DA15200000240, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000241, sizeof(A15200000241), &info, pump, &DA15200000241, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000242, sizeof(A15200000242), &info, pump, &DA15200000242, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000243, sizeof(A15200000243), &info, pump, &DA15200000243, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000244, sizeof(A15200000244), &info, pump, &DA15200000244, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000245, sizeof(A15200000245), &info, pump, &DA15200000245, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000246, sizeof(A15200000246), &info, pump, &DA15200000246, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000247, sizeof(A15200000247), &info, pump, &DA15200000247, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000248, sizeof(A15200000248), &info, pump, &DA15200000248, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000249, sizeof(A15200000249), &info, pump, &DA15200000249, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000250, sizeof(A15200000250), &info, pump, &DA15200000250, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000251, sizeof(A15200000251), &info, pump, &DA15200000251, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000252, sizeof(A15200000252), &info, pump, &DA15200000252, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000253, sizeof(A15200000253), &info, pump, &DA15200000253, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000254, sizeof(A15200000254), &info, pump, &DA15200000254, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000255, sizeof(A15200000255), &info, pump, &DA15200000255, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000256, sizeof(A15200000256), &info, pump, &DA15200000256, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000257, sizeof(A15200000257), &info, pump, &DA15200000257, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000258, sizeof(A15200000258), &info, pump, &DA15200000258, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000259, sizeof(A15200000259), &info, pump, &DA15200000259, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000260, sizeof(A15200000260), &info, pump, &DA15200000260, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000261, sizeof(A15200000261), &info, pump, &DA15200000261, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000262, sizeof(A15200000262), &info, pump, &DA15200000262, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000263, sizeof(A15200000263), &info, pump, &DA15200000263, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000264, sizeof(A15200000264), &info, pump, &DA15200000264, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000265, sizeof(A15200000265), &info, pump, &DA15200000265, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000266, sizeof(A15200000266), &info, pump, &DA15200000266, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000267, sizeof(A15200000267), &info, pump, &DA15200000267, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000268, sizeof(A15200000268), &info, pump, &DA15200000268, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000269, sizeof(A15200000269), &info, pump, &DA15200000269, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000270, sizeof(A15200000270), &info, pump, &DA15200000270, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000271, sizeof(A15200000271), &info, pump, &DA15200000271, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000272, sizeof(A15200000272), &info, pump, &DA15200000272, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000273, sizeof(A15200000273), &info, pump, &DA15200000273, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000274, sizeof(A15200000274), &info, pump, &DA15200000274, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000275, sizeof(A15200000275), &info, pump, &DA15200000275, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000276, sizeof(A15200000276), &info, pump, &DA15200000276, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000277, sizeof(A15200000277), &info, pump, &DA15200000277, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000278, sizeof(A15200000278), &info, pump, &DA15200000278, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000279, sizeof(A15200000279), &info, pump, &DA15200000279, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000280, sizeof(A15200000280), &info, pump, &DA15200000280, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000281, sizeof(A15200000281), &info, pump, &DA15200000281, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000282, sizeof(A15200000282), &info, pump, &DA15200000282, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000283, sizeof(A15200000283), &info, pump, &DA15200000283, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000284, sizeof(A15200000284), &info, pump, &DA15200000284, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000285, sizeof(A15200000285), &info, pump, &DA15200000285, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000287, sizeof(A15200000287), &info, pump, &DA15200000287, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000288, sizeof(A15200000288), &info, pump, &DA15200000288, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000291, sizeof(A15200000291), &info, pump, &DA15200000291, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000292, sizeof(A15200000292), &info, pump, &DA15200000292, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000293, sizeof(A15200000293), &info, pump, &DA15200000293, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000294, sizeof(A15200000294), &info, pump, &DA15200000294, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000295, sizeof(A15200000295), &info, pump, &DA15200000295, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000296, sizeof(A15200000296), &info, pump, &DA15200000296, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000297, sizeof(A15200000297), &info, pump, &DA15200000297, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000298, sizeof(A15200000298), &info, pump, &DA15200000298, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000299, sizeof(A15200000299), &info, pump, &DA15200000299, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000300, sizeof(A15200000300), &info, pump, &DA15200000300, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000301, sizeof(A15200000301), &info, pump, &DA15200000301, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000302, sizeof(A15200000302), &info, pump, &DA15200000302, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000303, sizeof(A15200000303), &info, pump, &DA15200000303, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000304, sizeof(A15200000304), &info, pump, &DA15200000304, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000320, sizeof(A15200000320), &info, pump, &DA15200000320, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000321, sizeof(A15200000321), &info, pump, &DA15200000321, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000322, sizeof(A15200000322), &info, pump, &DA15200000322, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000323, sizeof(A15200000323), &info, pump, &DA15200000323, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000324, sizeof(A15200000324), &info, pump, &DA15200000324, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000325, sizeof(A15200000325), &info, pump, &DA15200000325, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000326, sizeof(A15200000326), &info, pump, &DA15200000326, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000335, sizeof(A15200000335), &info, pump, &DA15200000335, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000336, sizeof(A15200000336), &info, pump, &DA15200000336, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000337, sizeof(A15200000337), &info, pump, &DA15200000337, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000338, sizeof(A15200000338), &info, pump, &DA15200000338, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000339, sizeof(A15200000339), &info, pump, &DA15200000339, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000348, sizeof(A15200000348), &info, pump, &DA15200000348, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000349, sizeof(A15200000349), &info, pump, &DA15200000349, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000350, sizeof(A15200000350), &info, pump, &DA15200000350, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000351, sizeof(A15200000351), &info, pump, &DA15200000351, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000352, sizeof(A15200000352), &info, pump, &DA15200000352, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000353, sizeof(A15200000353), &info, pump, &DA15200000353, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000354, sizeof(A15200000354), &info, pump, &DA15200000354, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000355, sizeof(A15200000355), &info, pump, &DA15200000355, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000356, sizeof(A15200000356), &info, pump, &DA15200000356, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000357, sizeof(A15200000357), &info, pump, &DA15200000357, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000358, sizeof(A15200000358), &info, pump, &DA15200000358, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15200000359, sizeof(A15200000359), &info, pump, &DA15200000359, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100001, sizeof(A15209100001), &info, pump, &DA15209100001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100002, sizeof(A15209100002), &info, pump, &DA15209100002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100003, sizeof(A15209100003), &info, pump, &DA15209100003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100004, sizeof(A15209100004), &info, pump, &DA15209100004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100005, sizeof(A15209100005), &info, pump, &DA15209100005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100006, sizeof(A15209100006), &info, pump, &DA15209100006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100007, sizeof(A15209100007), &info, pump, &DA15209100007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100008, sizeof(A15209100008), &info, pump, &DA15209100008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100009, sizeof(A15209100009), &info, pump, &DA15209100009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100010, sizeof(A15209100010), &info, pump, &DA15209100010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100011, sizeof(A15209100011), &info, pump, &DA15209100011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100012, sizeof(A15209100012), &info, pump, &DA15209100012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100013, sizeof(A15209100013), &info, pump, &DA15209100013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100014, sizeof(A15209100014), &info, pump, &DA15209100014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100015, sizeof(A15209100015), &info, pump, &DA15209100015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100016, sizeof(A15209100016), &info, pump, &DA15209100016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100017, sizeof(A15209100017), &info, pump, &DA15209100017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100018, sizeof(A15209100018), &info, pump, &DA15209100018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100019, sizeof(A15209100019), &info, pump, &DA15209100019, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100020, sizeof(A15209100020), &info, pump, &DA15209100020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100021, sizeof(A15209100021), &info, pump, &DA15209100021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100022, sizeof(A15209100022), &info, pump, &DA15209100022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100023, sizeof(A15209100023), &info, pump, &DA15209100023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100024, sizeof(A15209100024), &info, pump, &DA15209100024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100025, sizeof(A15209100025), &info, pump, &DA15209100025, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100026, sizeof(A15209100026), &info, pump, &DA15209100026, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100027, sizeof(A15209100027), &info, pump, &DA15209100027, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100028, sizeof(A15209100028), &info, pump, &DA15209100028, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100029, sizeof(A15209100029), &info, pump, &DA15209100029, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100030, sizeof(A15209100030), &info, pump, &DA15209100030, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100031, sizeof(A15209100031), &info, pump, &DA15209100031, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100032, sizeof(A15209100032), &info, pump, &DA15209100032, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100033, sizeof(A15209100033), &info, pump, &DA15209100033, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100034, sizeof(A15209100034), &info, pump, &DA15209100034, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100035, sizeof(A15209100035), &info, pump, &DA15209100035, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100036, sizeof(A15209100036), &info, pump, &DA15209100036, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100037, sizeof(A15209100037), &info, pump, &DA15209100037, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100038, sizeof(A15209100038), &info, pump, &DA15209100038, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100039, sizeof(A15209100039), &info, pump, &DA15209100039, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100040, sizeof(A15209100040), &info, pump, &DA15209100040, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100041, sizeof(A15209100041), &info, pump, &DA15209100041, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100042, sizeof(A15209100042), &info, pump, &DA15209100042, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100043, sizeof(A15209100043), &info, pump, &DA15209100043, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100044, sizeof(A15209100044), &info, pump, &DA15209100044, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100045, sizeof(A15209100045), &info, pump, &DA15209100045, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100046, sizeof(A15209100046), &info, pump, &DA15209100046, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100047, sizeof(A15209100047), &info, pump, &DA15209100047, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100048, sizeof(A15209100048), &info, pump, &DA15209100048, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100049, sizeof(A15209100049), &info, pump, &DA15209100049, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100050, sizeof(A15209100050), &info, pump, &DA15209100050, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100051, sizeof(A15209100051), &info, pump, &DA15209100051, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100052, sizeof(A15209100052), &info, pump, &DA15209100052, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100053, sizeof(A15209100053), &info, pump, &DA15209100053, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100054, sizeof(A15209100054), &info, pump, &DA15209100054, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209100055, sizeof(A15209100055), &info, pump, &DA15209100055, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209215115, sizeof(A15209215115), &info, pump, &DA15209215115, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209222006, sizeof(A15209222006), &info, pump, &DA15209222006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209222007, sizeof(A15209222007), &info, pump, &DA15209222007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209222008, sizeof(A15209222008), &info, pump, &DA15209222008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209222009, sizeof(A15209222009), &info, pump, &DA15209222009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209223006, sizeof(A15209223006), &info, pump, &DA15209223006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209223007, sizeof(A15209223007), &info, pump, &DA15209223007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209223008, sizeof(A15209223008), &info, pump, &DA15209223008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209223009, sizeof(A15209223009), &info, pump, &DA15209223009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209223013, sizeof(A15209223013), &info, pump, &DA15209223013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209223014, sizeof(A15209223014), &info, pump, &DA15209223014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209223101, sizeof(A15209223101), &info, pump, &DA15209223101, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209224016, sizeof(A15209224016), &info, pump, &DA15209224016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209224017, sizeof(A15209224017), &info, pump, &DA15209224017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209224104, sizeof(A15209224104), &info, pump, &DA15209224104, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209224111, sizeof(A15209224111), &info, pump, &DA15209224111, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209225023, sizeof(A15209225023), &info, pump, &DA15209225023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209225026, sizeof(A15209225026), &info, pump, &DA15209225026, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209226022, sizeof(A15209226022), &info, pump, &DA15209226022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209234019, sizeof(A15209234019), &info, pump, &DA15209234019, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209234020, sizeof(A15209234020), &info, pump, &DA15209234020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209234106, sizeof(A15209234106), &info, pump, &DA15209234106, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209234107, sizeof(A15209234107), &info, pump, &DA15209234107, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209234108, sizeof(A15209234108), &info, pump, &DA15209234108, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209234109, sizeof(A15209234109), &info, pump, &DA15209234109, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209234113, sizeof(A15209234113), &info, pump, &DA15209234113, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209234114, sizeof(A15209234114), &info, pump, &DA15209234114, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209235024, sizeof(A15209235024), &info, pump, &DA15209235024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209235025, sizeof(A15209235025), &info, pump, &DA15209235025, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209235116, sizeof(A15209235116), &info, pump, &DA15209235116, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209235117, sizeof(A15209235117), &info, pump, &DA15209235117, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209235119, sizeof(A15209235119), &info, pump, &DA15209235119, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209235120, sizeof(A15209235120), &info, pump, &DA15209235120, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209236027, sizeof(A15209236027), &info, pump, &DA15209236027, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209236122, sizeof(A15209236122), &info, pump, &DA15209236122, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209236123, sizeof(A15209236123), &info, pump, &DA15209236123, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209236124, sizeof(A15209236124), &info, pump, &DA15209236124, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209236125, sizeof(A15209236125), &info, pump, &DA15209236125, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209236126, sizeof(A15209236126), &info, pump, &DA15209236126, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209236127, sizeof(A15209236127), &info, pump, &DA15209236127, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209311001, sizeof(A15209311001), &info, pump, &DA15209311001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209312001, sizeof(A15209312001), &info, pump, &DA15209312001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209312004, sizeof(A15209312004), &info, pump, &DA15209312004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209313004, sizeof(A15209313004), &info, pump, &DA15209313004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209313011, sizeof(A15209313011), &info, pump, &DA15209313011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209314015, sizeof(A15209314015), &info, pump, &DA15209314015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209411002, sizeof(A15209411002), &info, pump, &DA15209411002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209412002, sizeof(A15209412002), &info, pump, &DA15209412002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209412003, sizeof(A15209412003), &info, pump, &DA15209412003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209413003, sizeof(A15209413003), &info, pump, &DA15209413003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209414010, sizeof(A15209414010), &info, pump, &DA15209414010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209414012, sizeof(A15209414012), &info, pump, &DA15209414012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209414018, sizeof(A15209414018), &info, pump, &DA15209414018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209415010, sizeof(A15209415010), &info, pump, &DA15209415010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209415012, sizeof(A15209415012), &info, pump, &DA15209415012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209415018, sizeof(A15209415018), &info, pump, &DA15209415018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209416021, sizeof(A15209416021), &info, pump, &DA15209416021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209416028, sizeof(A15209416028), &info, pump, &DA15209416028, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209422005, sizeof(A15209422005), &info, pump, &DA15209422005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209423005, sizeof(A15209423005), &info, pump, &DA15209423005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500001, sizeof(A15209500001), &info, pump, &DA15209500001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500002, sizeof(A15209500002), &info, pump, &DA15209500002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500003, sizeof(A15209500003), &info, pump, &DA15209500003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500004, sizeof(A15209500004), &info, pump, &DA15209500004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500005, sizeof(A15209500005), &info, pump, &DA15209500005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500006, sizeof(A15209500006), &info, pump, &DA15209500006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500007, sizeof(A15209500007), &info, pump, &DA15209500007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500008, sizeof(A15209500008), &info, pump, &DA15209500008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500009, sizeof(A15209500009), &info, pump, &DA15209500009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500010, sizeof(A15209500010), &info, pump, &DA15209500010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500011, sizeof(A15209500011), &info, pump, &DA15209500011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500012, sizeof(A15209500012), &info, pump, &DA15209500012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500013, sizeof(A15209500013), &info, pump, &DA15209500013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500014, sizeof(A15209500014), &info, pump, &DA15209500014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500015, sizeof(A15209500015), &info, pump, &DA15209500015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500016, sizeof(A15209500016), &info, pump, &DA15209500016, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500017, sizeof(A15209500017), &info, pump, &DA15209500017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500018, sizeof(A15209500018), &info, pump, &DA15209500018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500019, sizeof(A15209500019), &info, pump, &DA15209500019, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500020, sizeof(A15209500020), &info, pump, &DA15209500020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500021, sizeof(A15209500021), &info, pump, &DA15209500021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500022, sizeof(A15209500022), &info, pump, &DA15209500022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500023, sizeof(A15209500023), &info, pump, &DA15209500023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500024, sizeof(A15209500024), &info, pump, &DA15209500024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500025, sizeof(A15209500025), &info, pump, &DA15209500025, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500026, sizeof(A15209500026), &info, pump, &DA15209500026, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500027, sizeof(A15209500027), &info, pump, &DA15209500027, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500028, sizeof(A15209500028), &info, pump, &DA15209500028, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500029, sizeof(A15209500029), &info, pump, &DA15209500029, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500030, sizeof(A15209500030), &info, pump, &DA15209500030, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500031, sizeof(A15209500031), &info, pump, &DA15209500031, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500032, sizeof(A15209500032), &info, pump, &DA15209500032, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500033, sizeof(A15209500033), &info, pump, &DA15209500033, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500034, sizeof(A15209500034), &info, pump, &DA15209500034, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500035, sizeof(A15209500035), &info, pump, &DA15209500035, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500036, sizeof(A15209500036), &info, pump, &DA15209500036, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500037, sizeof(A15209500037), &info, pump, &DA15209500037, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500038, sizeof(A15209500038), &info, pump, &DA15209500038, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500039, sizeof(A15209500039), &info, pump, &DA15209500039, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500040, sizeof(A15209500040), &info, pump, &DA15209500040, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500041, sizeof(A15209500041), &info, pump, &DA15209500041, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500042, sizeof(A15209500042), &info, pump, &DA15209500042, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500043, sizeof(A15209500043), &info, pump, &DA15209500043, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500044, sizeof(A15209500044), &info, pump, &DA15209500044, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500045, sizeof(A15209500045), &info, pump, &DA15209500045, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500046, sizeof(A15209500046), &info, pump, &DA15209500046, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500047, sizeof(A15209500047), &info, pump, &DA15209500047, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500048, sizeof(A15209500048), &info, pump, &DA15209500048, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500049, sizeof(A15209500049), &info, pump, &DA15209500049, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500050, sizeof(A15209500050), &info, pump, &DA15209500050, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500051, sizeof(A15209500051), &info, pump, &DA15209500051, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500052, sizeof(A15209500052), &info, pump, &DA15209500052, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500053, sizeof(A15209500053), &info, pump, &DA15209500053, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500054, sizeof(A15209500054), &info, pump, &DA15209500054, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209500055, sizeof(A15209500055), &info, pump, &DA15209500055, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209600001, sizeof(A15209600001), &info, pump, &DA15209600001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209600002, sizeof(A15209600002), &info, pump, &DA15209600002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209600003, sizeof(A15209600003), &info, pump, &DA15209600003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209600004, sizeof(A15209600004), &info, pump, &DA15209600004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209600005, sizeof(A15209600005), &info, pump, &DA15209600005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209600006, sizeof(A15209600006), &info, pump, &DA15209600006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209600007, sizeof(A15209600007), &info, pump, &DA15209600007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209600020, sizeof(A15209600020), &info, pump, &DA15209600020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209600021, sizeof(A15209600021), &info, pump, &DA15209600021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209600022, sizeof(A15209600022), &info, pump, &DA15209600022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209600023, sizeof(A15209600023), &info, pump, &DA15209600023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209700001, sizeof(A15209700001), &info, pump, &DA15209700001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209700002, sizeof(A15209700002), &info, pump, &DA15209700002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209700003, sizeof(A15209700003), &info, pump, &DA15209700003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209700004, sizeof(A15209700004), &info, pump, &DA15209700004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209700005, sizeof(A15209700005), &info, pump, &DA15209700005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209700006, sizeof(A15209700006), &info, pump, &DA15209700006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800001, sizeof(A15209800001), &info, pump, &DA15209800001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800002, sizeof(A15209800002), &info, pump, &DA15209800002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800003, sizeof(A15209800003), &info, pump, &DA15209800003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800004, sizeof(A15209800004), &info, pump, &DA15209800004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800005, sizeof(A15209800005), &info, pump, &DA15209800005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800006, sizeof(A15209800006), &info, pump, &DA15209800006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800007, sizeof(A15209800007), &info, pump, &DA15209800007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800008, sizeof(A15209800008), &info, pump, &DA15209800008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800009, sizeof(A15209800009), &info, pump, &DA15209800009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800010, sizeof(A15209800010), &info, pump, &DA15209800010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800011, sizeof(A15209800011), &info, pump, &DA15209800011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800012, sizeof(A15209800012), &info, pump, &DA15209800012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800101, sizeof(A15209800101), &info, pump, &DA15209800101, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800102, sizeof(A15209800102), &info, pump, &DA15209800102, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800103, sizeof(A15209800103), &info, pump, &DA15209800103, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800104, sizeof(A15209800104), &info, pump, &DA15209800104, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800105, sizeof(A15209800105), &info, pump, &DA15209800105, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800106, sizeof(A15209800106), &info, pump, &DA15209800106, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800107, sizeof(A15209800107), &info, pump, &DA15209800107, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800108, sizeof(A15209800108), &info, pump, &DA15209800108, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800109, sizeof(A15209800109), &info, pump, &DA15209800109, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800110, sizeof(A15209800110), &info, pump, &DA15209800110, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800111, sizeof(A15209800111), &info, pump, &DA15209800111, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800112, sizeof(A15209800112), &info, pump, &DA15209800112, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800113, sizeof(A15209800113), &info, pump, &DA15209800113, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800114, sizeof(A15209800114), &info, pump, &DA15209800114, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800115, sizeof(A15209800115), &info, pump, &DA15209800115, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800116, sizeof(A15209800116), &info, pump, &DA15209800116, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800117, sizeof(A15209800117), &info, pump, &DA15209800117, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800118, sizeof(A15209800118), &info, pump, &DA15209800118, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800119, sizeof(A15209800119), &info, pump, &DA15209800119, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800120, sizeof(A15209800120), &info, pump, &DA15209800120, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209800121, sizeof(A15209800121), &info, pump, &DA15209800121, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209900001, sizeof(A15209900001), &info, pump, &DA15209900001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209900002, sizeof(A15209900002), &info, pump, &DA15209900002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209900003, sizeof(A15209900003), &info, pump, &DA15209900003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209900004, sizeof(A15209900004), &info, pump, &DA15209900004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209900005, sizeof(A15209900005), &info, pump, &DA15209900005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209900006, sizeof(A15209900006), &info, pump, &DA15209900006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209900007, sizeof(A15209900007), &info, pump, &DA15209900007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209900008, sizeof(A15209900008), &info, pump, &DA15209900008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209900009, sizeof(A15209900009), &info, pump, &DA15209900009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209900010, sizeof(A15209900010), &info, pump, &DA15209900010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209900021, sizeof(A15209900021), &info, pump, &DA15209900021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209900022, sizeof(A15209900022), &info, pump, &DA15209900022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209900023, sizeof(A15209900023), &info, pump, &DA15209900023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15209900024, sizeof(A15209900024), &info, pump, &DA15209900024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A15300900011, sizeof(A15300900011), &info, pump, &DA15300900011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110000001, sizeof(A16110000001), &info, pump, &DA16110000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110000002, sizeof(A16110000002), &info, pump, &DA16110000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110000003, sizeof(A16110000003), &info, pump, &DA16110000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110000004, sizeof(A16110000004), &info, pump, &DA16110000004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110000005, sizeof(A16110000005), &info, pump, &DA16110000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110000006, sizeof(A16110000006), &info, pump, &DA16110000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110000013, sizeof(A16110000013), &info, pump, &DA16110000013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110000015, sizeof(A16110000015), &info, pump, &DA16110000015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110000021, sizeof(A16110000021), &info, pump, &DA16110000021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110000022, sizeof(A16110000022), &info, pump, &DA16110000022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110000023, sizeof(A16110000023), &info, pump, &DA16110000023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110000024, sizeof(A16110000024), &info, pump, &DA16110000024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110000025, sizeof(A16110000025), &info, pump, &DA16110000025, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110000026, sizeof(A16110000026), &info, pump, &DA16110000026, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110000027, sizeof(A16110000027), &info, pump, &DA16110000027, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110001001, sizeof(A16110001001), &info, pump, &DA16110001001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110001002, sizeof(A16110001002), &info, pump, &DA16110001002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110001003, sizeof(A16110001003), &info, pump, &DA16110001003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110001005, sizeof(A16110001005), &info, pump, &DA16110001005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110001006, sizeof(A16110001006), &info, pump, &DA16110001006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110001007, sizeof(A16110001007), &info, pump, &DA16110001007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110001008, sizeof(A16110001008), &info, pump, &DA16110001008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110001009, sizeof(A16110001009), &info, pump, &DA16110001009, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110001010, sizeof(A16110001010), &info, pump, &DA16110001010, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110003001, sizeof(A16110003001), &info, pump, &DA16110003001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900002, sizeof(A16110900002), &info, pump, &DA16110900002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900007, sizeof(A16110900007), &info, pump, &DA16110900007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900018, sizeof(A16110900018), &info, pump, &DA16110900018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900022, sizeof(A16110900022), &info, pump, &DA16110900022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900024, sizeof(A16110900024), &info, pump, &DA16110900024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900025, sizeof(A16110900025), &info, pump, &DA16110900025, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900032, sizeof(A16110900032), &info, pump, &DA16110900032, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900042, sizeof(A16110900042), &info, pump, &DA16110900042, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900043, sizeof(A16110900043), &info, pump, &DA16110900043, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900044, sizeof(A16110900044), &info, pump, &DA16110900044, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900045, sizeof(A16110900045), &info, pump, &DA16110900045, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900046, sizeof(A16110900046), &info, pump, &DA16110900046, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900047, sizeof(A16110900047), &info, pump, &DA16110900047, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900048, sizeof(A16110900048), &info, pump, &DA16110900048, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900049, sizeof(A16110900049), &info, pump, &DA16110900049, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900050, sizeof(A16110900050), &info, pump, &DA16110900050, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900056, sizeof(A16110900056), &info, pump, &DA16110900056, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900057, sizeof(A16110900057), &info, pump, &DA16110900057, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900058, sizeof(A16110900058), &info, pump, &DA16110900058, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900059, sizeof(A16110900059), &info, pump, &DA16110900059, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900060, sizeof(A16110900060), &info, pump, &DA16110900060, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900061, sizeof(A16110900061), &info, pump, &DA16110900061, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900062, sizeof(A16110900062), &info, pump, &DA16110900062, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900063, sizeof(A16110900063), &info, pump, &DA16110900063, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900064, sizeof(A16110900064), &info, pump, &DA16110900064, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900065, sizeof(A16110900065), &info, pump, &DA16110900065, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900066, sizeof(A16110900066), &info, pump, &DA16110900066, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900067, sizeof(A16110900067), &info, pump, &DA16110900067, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900068, sizeof(A16110900068), &info, pump, &DA16110900068, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900069, sizeof(A16110900069), &info, pump, &DA16110900069, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900070, sizeof(A16110900070), &info, pump, &DA16110900070, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900071, sizeof(A16110900071), &info, pump, &DA16110900071, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900072, sizeof(A16110900072), &info, pump, &DA16110900072, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900073, sizeof(A16110900073), &info, pump, &DA16110900073, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900074, sizeof(A16110900074), &info, pump, &DA16110900074, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900075, sizeof(A16110900075), &info, pump, &DA16110900075, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900076, sizeof(A16110900076), &info, pump, &DA16110900076, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900077, sizeof(A16110900077), &info, pump, &DA16110900077, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900078, sizeof(A16110900078), &info, pump, &DA16110900078, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900079, sizeof(A16110900079), &info, pump, &DA16110900079, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900080, sizeof(A16110900080), &info, pump, &DA16110900080, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900081, sizeof(A16110900081), &info, pump, &DA16110900081, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900082, sizeof(A16110900082), &info, pump, &DA16110900082, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900083, sizeof(A16110900083), &info, pump, &DA16110900083, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900084, sizeof(A16110900084), &info, pump, &DA16110900084, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900085, sizeof(A16110900085), &info, pump, &DA16110900085, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900086, sizeof(A16110900086), &info, pump, &DA16110900086, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900087, sizeof(A16110900087), &info, pump, &DA16110900087, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16110900088, sizeof(A16110900088), &info, pump, &DA16110900088, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16111000004, sizeof(A16111000004), &info, pump, &DA16111000004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16111000005, sizeof(A16111000005), &info, pump, &DA16111000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16111000006, sizeof(A16111000006), &info, pump, &DA16111000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16111000007, sizeof(A16111000007), &info, pump, &DA16111000007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16111000013, sizeof(A16111000013), &info, pump, &DA16111000013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16111000014, sizeof(A16111000014), &info, pump, &DA16111000014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16111000017, sizeof(A16111000017), &info, pump, &DA16111000017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16111000018, sizeof(A16111000018), &info, pump, &DA16111000018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16111000019, sizeof(A16111000019), &info, pump, &DA16111000019, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16111000020, sizeof(A16111000020), &info, pump, &DA16111000020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16111000021, sizeof(A16111000021), &info, pump, &DA16111000021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16111000022, sizeof(A16111000022), &info, pump, &DA16111000022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16111000023, sizeof(A16111000023), &info, pump, &DA16111000023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16111000024, sizeof(A16111000024), &info, pump, &DA16111000024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16111000025, sizeof(A16111000025), &info, pump, &DA16111000025, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16111000026, sizeof(A16111000026), &info, pump, &DA16111000026, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16111000027, sizeof(A16111000027), &info, pump, &DA16111000027, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16112000004, sizeof(A16112000004), &info, pump, &DA16112000004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16112000005, sizeof(A16112000005), &info, pump, &DA16112000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16112000006, sizeof(A16112000006), &info, pump, &DA16112000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16112000007, sizeof(A16112000007), &info, pump, &DA16112000007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16112000013, sizeof(A16112000013), &info, pump, &DA16112000013, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16112000014, sizeof(A16112000014), &info, pump, &DA16112000014, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16112000015, sizeof(A16112000015), &info, pump, &DA16112000015, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16112000017, sizeof(A16112000017), &info, pump, &DA16112000017, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16112000018, sizeof(A16112000018), &info, pump, &DA16112000018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16112000019, sizeof(A16112000019), &info, pump, &DA16112000019, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16112000020, sizeof(A16112000020), &info, pump, &DA16112000020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16112000021, sizeof(A16112000021), &info, pump, &DA16112000021, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16112000022, sizeof(A16112000022), &info, pump, &DA16112000022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16112000023, sizeof(A16112000023), &info, pump, &DA16112000023, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16112000024, sizeof(A16112000024), &info, pump, &DA16112000024, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16112000025, sizeof(A16112000025), &info, pump, &DA16112000025, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16112000026, sizeof(A16112000026), &info, pump, &DA16112000026, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16112000027, sizeof(A16112000027), &info, pump, &DA16112000027, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16112003001, sizeof(A16112003001), &info, pump, &DA16112003001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A16113003001, sizeof(A16113003001), &info, pump, &DA16113003001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000011, sizeof(A18010000011), &info, pump, &DA18010000011, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000020, sizeof(A18010000020), &info, pump, &DA18010000020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000022, sizeof(A18010000022), &info, pump, &DA18010000022, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000025, sizeof(A18010000025), &info, pump, &DA18010000025, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000041, sizeof(A18010000041), &info, pump, &DA18010000041, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000043, sizeof(A18010000043), &info, pump, &DA18010000043, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000044, sizeof(A18010000044), &info, pump, &DA18010000044, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000045, sizeof(A18010000045), &info, pump, &DA18010000045, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000046, sizeof(A18010000046), &info, pump, &DA18010000046, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000047, sizeof(A18010000047), &info, pump, &DA18010000047, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000048, sizeof(A18010000048), &info, pump, &DA18010000048, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000049, sizeof(A18010000049), &info, pump, &DA18010000049, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000051, sizeof(A18010000051), &info, pump, &DA18010000051, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18010000052, sizeof(A18010000052), &info, pump, &DA18010000052, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18020000012, sizeof(A18020000012), &info, pump, &DA18020000012, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18020000046, sizeof(A18020000046), &info, pump, &DA18020000046, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18030000006, sizeof(A18030000006), &info, pump, &DA18030000006, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18040000007, sizeof(A18040000007), &info, pump, &DA18040000007, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18040000020, sizeof(A18040000020), &info, pump, &DA18040000020, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18050000032, sizeof(A18050000032), &info, pump, &DA18050000032, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18050000033, sizeof(A18050000033), &info, pump, &DA18050000033, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18060000001, sizeof(A18060000001), &info, pump, &DA18060000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18060000030, sizeof(A18060000030), &info, pump, &DA18060000030, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18060000031, sizeof(A18060000031), &info, pump, &DA18060000031, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18060000033, sizeof(A18060000033), &info, pump, &DA18060000033, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18070000036, sizeof(A18070000036), &info, pump, &DA18070000036, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18070000037, sizeof(A18070000037), &info, pump, &DA18070000037, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18080000008, sizeof(A18080000008), &info, pump, &DA18080000008, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18100000018, sizeof(A18100000018), &info, pump, &DA18100000018, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18300000001, sizeof(A18300000001), &info, pump, &DA18300000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18300000002, sizeof(A18300000002), &info, pump, &DA18300000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18300000003, sizeof(A18300000003), &info, pump, &DA18300000003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18300000004, sizeof(A18300000004), &info, pump, &DA18300000004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A18300000005, sizeof(A18300000005), &info, pump, &DA18300000005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37100300002, sizeof(A37100300002), &info, pump, &DA37100300002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37100400002, sizeof(A37100400002), &info, pump, &DA37100400002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37100400003, sizeof(A37100400003), &info, pump, &DA37100400003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37110400002, sizeof(A37110400002), &info, pump, &DA37110400002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37110500002, sizeof(A37110500002), &info, pump, &DA37110500002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37120400002, sizeof(A37120400002), &info, pump, &DA37120400002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37120400003, sizeof(A37120400003), &info, pump, &DA37120400003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37120400004, sizeof(A37120400004), &info, pump, &DA37120400004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37120500002, sizeof(A37120500002), &info, pump, &DA37120500002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37120500003, sizeof(A37120500003), &info, pump, &DA37120500003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37130000001, sizeof(A37130000001), &info, pump, &DA37130000001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37130400002, sizeof(A37130400002), &info, pump, &DA37130400002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37130500002, sizeof(A37130500002), &info, pump, &DA37130500002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37140300002, sizeof(A37140300002), &info, pump, &DA37140300002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37140400002, sizeof(A37140400002), &info, pump, &DA37140400002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37150300002, sizeof(A37150300002), &info, pump, &DA37150300002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37150400002, sizeof(A37150400002), &info, pump, &DA37150400002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37150500002, sizeof(A37150500002), &info, pump, &DA37150500002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37170500002, sizeof(A37170500002), &info, pump, &DA37170500002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37190000002, sizeof(A37190000002), &info, pump, &DA37190000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37190500001, sizeof(A37190500001), &info, pump, &DA37190500001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37200000002, sizeof(A37200000002), &info, pump, &DA37200000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37200500001, sizeof(A37200500001), &info, pump, &DA37200500001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37200500002, sizeof(A37200500002), &info, pump, &DA37200500002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37210300002, sizeof(A37210300002), &info, pump, &DA37210300002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37210400002, sizeof(A37210400002), &info, pump, &DA37210400002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37230500001, sizeof(A37230500001), &info, pump, &DA37230500001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37250400003, sizeof(A37250400003), &info, pump, &DA37250400003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37250400004, sizeof(A37250400004), &info, pump, &DA37250400004, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37250400005, sizeof(A37250400005), &info, pump, &DA37250400005, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37250500002, sizeof(A37250500002), &info, pump, &DA37250500002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37260000002, sizeof(A37260000002), &info, pump, &DA37260000002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37260200001, sizeof(A37260200001), &info, pump, &DA37260200001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37260400002, sizeof(A37260400002), &info, pump, &DA37260400002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37260500002, sizeof(A37260500002), &info, pump, &DA37260500002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37260600001, sizeof(A37260600001), &info, pump, &DA37260600001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37270500002, sizeof(A37270500002), &info, pump, &DA37270500002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37280300001, sizeof(A37280300001), &info, pump, &DA37280300001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37280300002, sizeof(A37280300002), &info, pump, &DA37280300002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37280400001, sizeof(A37280400001), &info, pump, &DA37280400001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37280400002, sizeof(A37280400002), &info, pump, &DA37280400002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37280400003, sizeof(A37280400003), &info, pump, &DA37280400003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37280500001, sizeof(A37280500001), &info, pump, &DA37280500001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37280500003, sizeof(A37280500003), &info, pump, &DA37280500003, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37290300001, sizeof(A37290300001), &info, pump, &DA37290300001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37290400001, sizeof(A37290400001), &info, pump, &DA37290400001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37290500001, sizeof(A37290500001), &info, pump, &DA37290500001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37300600001, sizeof(A37300600001), &info, pump, &DA37300600001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37300600002, sizeof(A37300600002), &info, pump, &DA37300600002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37300700001, sizeof(A37300700001), &info, pump, &DA37300700001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37310100001, sizeof(A37310100001), &info, pump, &DA37310100001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37310200001, sizeof(A37310200001), &info, pump, &DA37310200001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37310200002, sizeof(A37310200002), &info, pump, &DA37310200002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37310300001, sizeof(A37310300001), &info, pump, &DA37310300001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37310300002, sizeof(A37310300002), &info, pump, &DA37310300002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37310400001, sizeof(A37310400001), &info, pump, &DA37310400001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37310400002, sizeof(A37310400002), &info, pump, &DA37310400002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37310500001, sizeof(A37310500001), &info, pump, &DA37310500001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37310500002, sizeof(A37310500002), &info, pump, &DA37310500002, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37310600001, sizeof(A37310600001), &info, pump, &DA37310600001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37320100001, sizeof(A37320100001), &info, pump, &DA37320100001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37320300001, sizeof(A37320300001), &info, pump, &DA37320300001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37320400001, sizeof(A37320400001), &info, pump, &DA37320400001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37320500001, sizeof(A37320500001), &info, pump, &DA37320500001, 0);
    D3DX11CreateShaderResourceViewFromMemory(g_pd3dDevice, A37320600001, sizeof(A37320600001), &info, pump, &DA37320600001, 0);
}


std::map<std::string, Item> initializeItem() {
    return {

        // 装备
        {"11010001001", {u8"老式钢盔", DA11010001001, 1, 1481}},
        {"11010001002", {u8"安保头盔", DA11010001002, 1, 1768}},
        {"11010001003", {u8"奔尼帽", DA11010001003, 1, 2062}},
        {"11010001004", {u8"户外棒球帽", DA11010001004, 1, 9190}},
        {"11010001006", {u8"唐吉的幸运帽", DA11010001006, 1, 1481}},
        {"11010002001", {u8"复古摩托头盔", DA11010002001, 2, 8349}},
        {"11010002002", {u8"H01 战术头盔", DA11010002002, 2, 6627}},
        {"11010002003", {u8"DRO 战术头盔", DA11010002003, 2, 7592}},
        {"11010002004", {u8"MC 防弹头盔", DA11010002004, 2, 9998}},
        {"11010002005", {u8"MC 夜视防弹头盔", DA11010002005, 2, 0}},
        {"11010003001", {u8"防暴头盔", DA11010003001, 3, 17377}},
        {"11010003002", {u8"H07 战术头盔", DA11010003002, 3, 17892}},
        {"11010003003", {u8"DAS 防弹头盔", DA11010003003, 3, 28221}},
        {"11010003004", {u8"MC201 防弹头盔", DA11010003004, 3, 29741}},
        {"11010003005", {u8"哈夫克复合头盔", NULL, 3, 33314}},
        {"11010003006", {u8"MC201 夜视防弹头盔", DA11010003006, 3, 0}},
        {"11010004001", {u8"D6 战术头盔", DA11010004001, 4, 37273}},
        {"11010004002", {u8"MHS 战术头盔", DA11010004002, 4, 50323}},
        {"11010004003", {u8"DICH 训练头盔", DA11010004003, 4, 63744}},
        {"11010004004", {u8"GT1 战术头盔", DA11010004004, 4, 62451}},
        {"11010004005", {u8"蛟龙行动-战术头盔", DA11010004005, 4, 62451}},
        {"11010004006", {u8"哈夫克特种头盔", NULL, 4, 126162}},
        {"11010004007", {u8"DICH 夜视训练头盔", DA11010004007, 4, 0}},
        {"11010004008", {u8"GT1 烽火战术头盔", DA11010004008, 4, 63744}},
        {"11010005001", {u8"Mask-1铁壁头盔", DA11010005001, 5, 94389}},
        {"11010005002", {u8"H09 防暴头盔", DA11010005002, 5, 118801}},
        {"11010005003", {u8"DICH-1战术头盔", DA11010005003, 5, 140031}},
        {"11010005004", {u8"GN 重型头盔", DA11010005004, 5, 130660}},
        {"11010005005", {u8"全球力量装甲头盔", NULL, 5, 206759}},
        {"11010005006", {u8"哈夫克装甲头盔", NULL, 5, 205597}},
        {"11010005009", {u8"GN 重型夜视头盔", DA11010005009, 5, 261320}},
        {"11010005010", {u8"GN 久战重型夜视头盔", DA11010005010, 5, 104528}},
        {"11010005011", {u8"赤枭装甲防弹面具", DA11010005011, 5, 162384}},
        {"11010005012", {u8"DICH-1 烽火战术头盔", DA11010005012, 5, 140031}},
        {"11010005013", {u8"GT 战术头盔", DA11010005013, 4, 140031}},
        {"11010006001", {u8"不上", DA11010006001, 6, 223011}},
        {"11010006002", {u8"H70 精英头盔", DA11010006002, 6, 265981}},
        {"11010006003", {u8"DICH-9重型头盔", DA11010006003, 6, 340706}},
        {"11010006004", {u8"GT5 指挥官头盔", DA11010006004, 6, 327935}},
        {"11010006005", {u8"幸运头盔", DA11010006005, 6, 1}},
        {"11010006007", {u8"H70 夜视精英头盔", DA11010006007, 6, 531962}},
        {"11050001001", {u8"摩托马甲", DA11050001001, 1, 1830}},
        {"11050001002", {u8"安保防弹衣", DA11050001002, 1, 2170}},
        {"11050001003", {u8"尼龙防弹衣", DA11050001003, 1, 2805}},
        {"11050001004", {u8"轻型防弹衣", DA11050001004, 1, 3520}},
        {"11050002001", {u8"简易防刺服", DA11050002001, 2, 5766}},
        {"11050002002", {u8"HT战术背心", DA11050002002, 2, 7296}},
        {"11050002003", {u8"TG战术防弹衣", DA11050002003, 2, 9509}},
        {"11050002004", {u8"通用战术背心", DA11050002004, 2, 12686}},
        {"11050003001", {u8"制式防弹背心", DA11050003001, 3, 22379}},
        {"11050003002", {u8"Hvk快拆防弹衣", DA11050003002, 3, 25115}},
        {"11050003003", {u8"TG-H防弹衣", DA11050003003, 3, 33359}},
        {"11050003004", {u8"射手战术背心", DA11050003004, 3, 38267}},
        {"11050004001", {u8"武士防弹背心", DA11050004001, 4, 54492}},
        {"11050004002", {u8"突击手防弹背心", DA11050004002, 4, 70920}},
        {"11050004003", {u8"DT-AVS防弹衣", DA11050004003, 4, 78391}},
        {"11050004004", {u8"MK-2战术背心", DA11050004004, 4, 84491}},
        {"11050004005", {u8"全球力量特种防弹衣", NULL, 4, 96552}},
        {"11050004007", {u8"HMP特勤防弹衣", DA11050004007, 4, 52176}},
        {"11050004008", {u8"蛟龙行动-战术背心", DA11050004008, 4, 84491}},
        {"11050004009", {u8"DT-AVS 烽火防弹衣", DA11050004009, 4, 78391}},
        {"11050005001", {u8"精英防弹背心", DA11050005001, 5, 143170}},
        {"11050005002", {u8"Hvk-2防弹衣", DA11050005002, 5, 185249}},
        {"11050005003", {u8"FS复合防弹衣", DA11050005003, 5, 186313}},
        {"11050005004", {u8"重型突击背心", DA11050005004, 5, 210606}},
        {"11050005007", {u8"赤枭重装突击背心", DA11050005007, 5, 179343}},
        {"11050005008", {u8"FS 烽火复合防弹衣", DA11050005008, 5, 186313}},
        {"11050005009", {u8"MK-1 防弹背心", DA11050005009, 4, 186313}},
        {"11050006001", {u8"金刚防弹衣", DA11050006001, 6, 382878}},
        {"11050006002", {u8"HA-2重型防弹衣", DA11050006002, 6, 337936}},
        {"11050006003", {u8"特里克MAS2.0装甲", DA11050006003, 6, 381582}},
        {"11050006004", {u8"泰坦防弹装甲", DA11050006004, 6, 426002}},
        {"11070001001", {u8"便携胸包", DA11070001001, 1, 1750}},
        {"11070001002", {u8"快速侦察胸挂", DA11070001002, 1, 1750}},
        {"11070001003", {u8"轻型战术胸挂", DA11070001003, 1, 1875}},
        {"11070001004", {u8"简易挂载包", DA11070001004, 1, 1875}},
        {"11070002001", {u8"尼龙挎包", DA11070002001, 2, 2875}},
        {"11070002002", {u8"HK3便携胸挂", DA11070002002, 2, 3000}},
        {"11070002003", {u8"D01轻型胸挂", DA11070002003, 2, 3125}},
        {"11070002004", {u8"通用战术胸挂", DA11070002004, 2, 3750}},
        {"11070003001", {u8"简易携行弹挂", DA11070003001, 3, 4125}},
        {"11070003002", {u8"HD3战术胸挂", DA11070003002, 3, 4629}},
        {"11070003003", {u8"DSA战术胸挂", DA11070003003, 3, 5257}},
        {"11070003004", {u8"G01战术弹挂", DA11070003004, 3, 6757}},
        {"11070004001", {u8"强袭战术背心", DA11070004001, 4, 8600}},
        {"11070004002", {u8"突击者战术背心", DA11070004002, 4, 20436}},
        {"11070004003", {u8"DRC先进侦察胸挂", DA11070004003, 4, 32300}},
        {"11070004004", {u8"GIR野战胸挂", DA11070004004, 4, 51733}},
        {"11070004005", {u8"蛟龙行动-战术胸挂", DA11070004005, 4, 51733}},
        {"11070005001", {u8"飓风战术胸挂", DA11070005001, 5, 60667}},
        {"11070005002", {u8"指挥官战术背心", DA11070005002, 5, 24520}},
        {"11070005003", {u8"黑鹰野战胸挂", DA11070005003, 5, 77228}},
        {"11070005004", {u8"DAR突击手胸挂", DA11070005004, 5, 118318}},
        {"11080001001", {u8"斜挎包", DA11080001001, 1, 2500}},
        {"11080001002", {u8"运动背包", DA11080001002, 1, 3611}},
        {"11080001003", {u8"旅行背包", DA11080001003, 1, 4722}},
        {"11080001004", {u8"DG运动背包", DA11080001004, 1, 5833}},
        {"11080001005", {u8"帆布背囊", DA11080001005, 1, 4722}},
        {"11080002001", {u8"轻型户外背包", DA11080002001, 2, 5833}},
        {"11080002002", {u8"战术快拆背包", DA11080002002, 2, 7500}},
        {"11080002003", {u8"突袭战术背包", DA11080002003, 2, 7500}},
        {"11080002004", {u8"露营背包", DA11080002004, 2, 7500}},
        {"11080003001", {u8"大型登山包", DA11080003001, 3, 7720}},
        {"11080003002", {u8"3H战术背包", DA11080003002, 3, 11400}},
        {"11080003003", {u8"DASH战术背包", DA11080003003, 3, 13176}},
        {"11080003004", {u8"GA野战背包", DA11080003004, 3, 15000}},
        {"11080003005", {u8"雨林猎手背包", DA11080003005, 3, 17100}},
        {"11080004001", {u8"MAP侦察背包", DA11080004001, 4, 22008}},
        {"11080004002", {u8"野战徒步背包", DA11080004002, 4, 22440}},
        {"11080004003", {u8"D2战术登山包", DA11080004003, 4, 24600}},
        {"11080004004", {u8"GT1户外登山包", DA11080004004, 4, 27500}},
        {"11080004005", {u8"生存战术背包", DA11080004005, 4, 30680}},
        {"11080004006", {u8"蛟龙行动-战术背包", DA11080004006, 4, 30680}},
        {"11080005001", {u8"ALS背负系统", DA11080005001, 5, 31800}},
        {"11080005002", {u8"HLS-2重型背包", DA11080005002, 5, 32150}},
        {"11080005003", {u8"D3战术登山包", DA11080005003, 5, 37400}},
        {"11080005004", {u8"GT5野战背包", DA11080005004, 5, 45000}},
        {"11080005005", {u8"GT5野战背包", DA11080005005, 5, 45000}},
        {"11080006002", {u8"重型登山包", DA11080006002, 6, 85817}},
        {"11080006003", {u8"D7战术背包", DA11080006003, 6, 63429}},
        {"11080006004", {u8"GTO重型战术包", DA11080006004, 6, 145286}},
        {"11090000001", {u8"基础安全箱", DA11090000001, 2, 0}},
        {"11090000002", {u8"进阶安全箱", DA11090000002, 3, 0}},
        {"11090000003", {u8"高级安全箱", DA11090000003, 4, 0}},
        {"11090000004", {u8"顶级安全箱", DA11090000004, 5, 0}},
        {"11090000012", {u8"进阶安全箱", DA11090000012, 3, 0}},
        {"11090000013", {u8"高级安全箱", DA11090000013, 4, 0}},
        {"11090000014", {u8"顶级安全箱", DA11090000014, 5, 0}},
        {"11090000022", {u8"进阶安全箱", DA11090000022, 3, 0}},
        {"11090000023", {u8"高级安全箱", DA11090000023, 4, 0}},
        {"11090000024", {u8"顶级安全箱", DA11090000024, 5, 0}},
        {"11090000032", {u8"进阶安全箱", DA11090000032, 3, 0}},
        {"11090000033", {u8"高级安全箱", DA11090000033, 4, 0}},
        {"11090000034", {u8"顶级安全箱", DA11090000034, 5, 0}},
        {"11090000042", {u8"进阶安全箱", DA11090000042, 3, 0}},
        {"11090000043", {u8"高级安全箱", DA11090000043, 4, 0}},
        {"11090000044", {u8"顶级安全箱", DA11090000044, 5, 0}},
        {"11090000052", {u8"进阶安全箱", DA11090000052, 3, 0}},
        {"11090000053", {u8"高级安全箱", DA11090000053, 4, 0}},
        {"11090000054", {u8"顶级安全箱", DA11090000054, 5, 0}},
        {"11090000062", {u8"进阶安全箱", DA11090000062, 3, 0}},
        {"11090000063", {u8"高级安全箱", DA11090000063, 4, 0}},
        {"11090000064", {u8"顶级安全箱", DA11090000064, 5, 0}},
        {"11090000072", {u8"进阶安全箱", DA11090000072, 3, 0}},
        {"11090000073", {u8"高级安全箱", DA11090000073, 4, 0}},
        {"11090000074", {u8"顶级安全箱", DA11090000074, 5, 0}},
        {"11090000082", {u8"进阶安全箱", DA11090000082, 3, 0}},
        {"11090000083", {u8"高级安全箱", DA11090000083, 4, 0}},
        {"11090000084", {u8"顶级安全箱", DA11090000084, 5, 0}},
        {"11090000092", {u8"进阶安全箱", DA11090000092, 3, 0}},
        {"11090000093", {u8"高级安全箱", DA11090000093, 4, 0}},
        {"11090000094", {u8"顶级安全箱", DA11090000094, 5, 0}},
        {"11090000102", {u8"进阶安全箱", DA11090000102, 3, 0}},
        {"11090000103", {u8"高级安全箱", DA11090000103, 4, 0}},
        {"11090000104", {u8"顶级安全箱", DA11090000104, 5, 0}},
        {"11090000112", {u8"进阶安全箱", DA11090000112, 3, 0}},
        {"11090000113", {u8"高级安全箱", DA11090000113, 4, 0}},
        {"11090000114", {u8"顶级安全箱", DA11090000114, 5, 0}},
        {"11090000122", {u8"进阶安全箱", DA11090000122, 3, 0}},
        {"11090000123", {u8"高级安全箱", DA11090000123, 4, 0}},
        {"11090000124", {u8"顶级安全箱", DA11090000124, 5, 0}},
        {"11090000993", {u8"黑鹰特权安全箱", DA11090000993, 4, 0}},
        {"11100001001", {u8"头盔和护甲", DA11100001001, 1, 2500}},
        {"11100001002", {u8"中型头甲组合", NULL, 1, 2500}},
        {"11100001003", {u8"重型头甲组合", NULL, 1, 2500}},
        {"11100200001", {u8"98式军用望远镜", DA11100200001, 4, 1}},
        {"11120000001", {u8"基础门禁卡包", DA11120000001, 2, 0}},
        {"11120000002", {u8"进阶门禁卡包", DA11120000002, 3, 0}},
        {"11120000003", {u8"高级门禁卡包", DA11120000003, 4, 0}},
        {"11120000004", {u8"顶级门禁卡包", DA11120000004, 5, 0}},
        {"11120000005", {u8"特种门禁卡包", DA11120000005, 5, 0}},
        {"11120000006", {u8"哈夫克中级门卡包", DA11120000006, 4, 0}},
        {"11120000007", {u8"哈夫克高级门卡包", DA11120000007, 4, 0}},
        {"11120000008", {u8"三角洲初级门卡包", DA11120000008, 5, 0}},
        {"11120000009", {u8"内测专属限时门卡包", DA11120000009, 5, 0}},
        {"11120000010", {u8"三角洲高级门卡包", NULL, 5, 0}},
        {"11120000012", {u8"进阶门禁卡包", DA11120000012, 3, 0}},
        {"11120000013", {u8"高级门禁卡包", DA11120000013, 4, 0}},
        {"11120000014", {u8"顶级门禁卡包", DA11120000014, 5, 0}},
        {"11120000015", {u8"特种门禁卡包", DA11120000015, 5, 0}},
        {"11120000022", {u8"进阶门禁卡包", DA11120000022, 3, 0}},
        {"11120000023", {u8"高级门禁卡包", DA11120000023, 4, 0}},
        {"11120000024", {u8"顶级门禁卡包", DA11120000024, 5, 0}},
        {"11120000025", {u8"特种门禁卡包", DA11120000025, 5, 0}},
        {"11120000032", {u8"进阶门禁卡包", DA11120000032, 3, 0}},
        {"11120000033", {u8"高级门禁卡包", DA11120000033, 4, 0}},
        {"11120000034", {u8"顶级门禁卡包", DA11120000034, 5, 0}},
        {"11120000035", {u8"特种门禁卡包", DA11120000035, 5, 0}},
        {"11120000042", {u8"进阶门禁卡包", DA11120000042, 3, 0}},
        {"11120000043", {u8"高级门禁卡包", DA11120000043, 4, 0}},
        {"11120000044", {u8"顶级门禁卡包", DA11120000044, 5, 0}},
        {"11120000045", {u8"特种门禁卡包", DA11120000045, 5, 0}},

        // 配件
        {"13020000105", {u8"M16A4 A2长枪管2", NULL, 3, 5607}},
        {"13020000106", {u8"M4A1长枪管", NULL, 3, 5607}},
        {"13020000107", {u8"M4A1重枪管", NULL, 3, 5607}},
        {"13020000108", {u8"M4A1轻枪管", NULL, 3, 5607}},
        {"13020000117", {u8"QBZ-17长枪管", NULL, 2, 3790}},
        {"13020000119", {u8"QBZ-17重枪管", NULL, 3, 10202}},
        {"13020000122", {u8"QBZ-17轻枪管", NULL, 3, 8289}},
        {"13020000124", {u8"QBZ-17短枪管", NULL, 3, 13602}},
        {"13020000125", {u8"ASh-12长枪管", NULL, 3, 11310}},
        {"13020000127", {u8"ASh-12重枪管", NULL, 2, 5113}},
        {"13020000129", {u8"ASh-12短枪管", NULL, 3, 13158}},
        {"13020000130", {u8"ASh-12轻枪管", NULL, 3, 6854}},
        {"13020000137", {u8".45acp SMG超长枪管", NULL, 3, 12365}},
        {"13020000138", {u8".45acp SMG长枪管", NULL, 3, 12365}},
        {"13020000139", {u8".45acp SMG重枪管", NULL, 3, 12365}},
        {"13020000140", {u8".45acp SMG轻枪管", NULL, 3, 12365}},
        {"13020000141", {u8".45acp SMG短枪管", NULL, 3, 12365}},
        {"13020000143", {u8"M1014长枪管", NULL, 3, 5568}},
        {"13020000145", {u8"M1014重枪管", NULL, 3, 5568}},
        {"13020000147", {u8"M1014轻枪管", NULL, 3, 5568}},
        {"13020000148", {u8"M1014短枪管", NULL, 3, 5568}},
        {"13020000149", {u8"S12K长枪管", NULL, 3, 12020}},
        {"13020000152", {u8"S12K重枪管", NULL, 3, 12020}},
        {"13020000153", {u8"S12K短枪管", NULL, 3, 12020}},
        {"13020000154", {u8"S12K轻枪管", NULL, 3, 12020}},
        {"13020000157", {u8"PKM轻枪管", NULL, 3, 16180}},
        {"13020000158", {u8"PKM短枪管", NULL, 3, 16180}},
        {"13020000159", {u8"PKM长枪管", NULL, 3, 16180}},
        {"13020000160", {u8"PKM重枪管", NULL, 3, 16180}},
        {"13020000161", {u8"沙漠之鹰长枪管", NULL, 2, 5220}},
        {"13020000163", {u8"沙漠之鹰重枪管", NULL, 2, 5220}},
        {"13020000165", {u8"沙漠之鹰轻枪管", NULL, 2, 5220}},
        {"13020000166", {u8"沙漠之鹰短枪管", NULL, 2, 5220}},
        {"13020000167", {u8".357口径左轮长枪管", DA13020000167, 2, 3027}},
        {"13020000168", {u8".357口径左轮重枪管", NULL, 3, 6960}},
        {"13020000169", {u8".357口径左轮长枪管2-Tactical", NULL, 3, 5627}},
        {"13020000170", {u8".357口径左轮短枪管", NULL, 3, 6960}},
        {"13020000171", {u8".357口径左轮轻枪管", NULL, 3, 7440}},
        {"13020000172", {u8".357口径左轮长枪管2-Carbine", NULL, 3, 6134}},
        {"13020000173", {u8"AR特勤一体消音组合", DA13020000173, 4, 51019}},
        {"13020000174", {u8"R93长枪管", NULL, 3, 8525}},
        {"13020000175", {u8"R93重枪管", NULL, 2, 7934}},
        {"13020000176", {u8"R93轻枪管", NULL, 3, 8462}},
        {"13020000177", {u8"R93短枪管", NULL, 3, 6854}},
        {"13020000178", {u8"M1014长枪管2-XRail", NULL, 3, 8352}},
        {"13020000184", {u8"M7长枪管", NULL, 3, 16487}},
        {"13020000185", {u8"M7重枪管", NULL, 3, 16487}},
        {"13020000196", {u8"M4A1短枪管", NULL, 3, 5607}},
        {"13020000197", {u8"M4A1内置消音枪管", NULL, 3, 12020}},
        {"13020000198", {u8"M7轻枪管", NULL, 3, 16487}},
        {"13020000199", {u8"M7内置消音枪管", NULL, 4, 27520}},
        {"13020000204", {u8"AK-74X超长枪管", NULL, 3, 8583}},
        {"13020000205", {u8"AK-74X长枪管", NULL, 3, 8583}},
        {"13020000206", {u8"AK-74X重枪管", NULL, 3, 8583}},
        {"13020000207", {u8"AK-74X轻枪管", NULL, 3, 8583}},
        {"13020000208", {u8"AK-74X短枪管", NULL, 3, 8583}},
        {"13020000209", {u8"QBZ95-1长枪管", NULL, 2, 4176}},
        {"13020000210", {u8"QBZ95-1重枪管", NULL, 2, 4176}},
        {"13020000211", {u8"QBZ95-1轻枪管", NULL, 2, 4176}},
        {"13020000212", {u8"QBZ95-1短枪管", NULL, 2, 4176}},
        {"13020000213", {u8"P90长枪管", NULL, 3, 15168}},
        {"13020000214", {u8"P90重枪管", NULL, 3, 15168}},
        {"13020000215", {u8"P90短枪管", NULL, 3, 15168}},
        {"13020000216", {u8"SVD超长枪管", NULL, 3, 18202}},
        {"13020000217", {u8"SVD长枪管", NULL, 3, 18202}},
        {"13020000218", {u8"SVD重枪管", NULL, 3, 18202}},
        {"13020000219", {u8"M14超长枪管", NULL, 3, 12701}},
        {"13020000220", {u8"M14重枪管", NULL, 3, 12701}},
        {"13020000221", {u8"M14轻枪管", NULL, 3, 12701}},
        {"13020000222", {u8"Mini-14超长枪管", NULL, 2, 5177}},
        {"13020000223", {u8"Mini-14轻枪管", NULL, 3, 11913}},
        {"13020000224", {u8"Mini-14短枪管改款", NULL, 3, 22800}},
        {"13020000225", {u8"SKS超长枪管", NULL, 2, 6308}},
        {"13020000226", {u8"SKS轻枪管", NULL, 2, 6308}},
        {"13020000227", {u8"VSS重枪管", NULL, 4, 28300}},
        {"13020000228", {u8"VSS轻枪管", NULL, 3, 15422}},
        {"13020000229", {u8"VSS短枪管", NULL, 4, 30500}},
        {"13020000230", {u8"SV98升华超长枪管", DA13020000230, 3, 19522}},
        {"13020000231", {u8"SV98龙萤轻枪管", DA13020000231, 3, 19483}},
        {"13020000232", {u8"M700超长枪管", NULL, 3, 14112}},
        {"13020000233", {u8"M700长枪管", NULL, 3, 14112}},
        {"13020000234", {u8"M700轻枪管", NULL, 3, 14112}},
        {"13020000235", {u8"M700短枪管", NULL, 3, 14112}},
        {"13020000236", {u8"CSLR5超长枪管", NULL, 3, 13491}},
        {"13020000237", {u8"CSLR5轻枪管", NULL, 3, 22665}},
        {"13020000238", {u8"M249重枪管", NULL, 4, 22720}},
        {"13020000239", {u8"M249犀牛长枪管", DA13020000239, 3, 25752}},
        {"13020000240", {u8"M870超长枪管", NULL, 2, 4427}},
        {"13020000241", {u8"M870长枪管", NULL, 2, 4427}},
        {"13020000242", {u8"M870轻枪管", NULL, 3, 11913}},
        {"13020000243", {u8"QSZ92G长枪管", NULL, 2, 1351}},
        {"13020000244", {u8"QSZ92G轻枪管", NULL, 3, 2702}},
        {"13020000245", {u8"QSZ92G短枪管", NULL, 3, 3897}},
        {"13020000246", {u8"G18长枪管", NULL, 3, 4176}},
        {"13020000247", {u8"G18重枪管", NULL, 3, 4176}},
        {"13020000248", {u8"G18短枪管", NULL, 3, 4176}},
        {"13020000249", {u8"G18轻枪管", NULL, 3, 4176}},
        {"13020000250", {u8"K416长枪管", NULL, 4, 24768}},
        {"13020000251", {u8"K416重枪管", NULL, 4, 24768}},
        {"13020000252", {u8"K416轻枪管", NULL, 4, 24768}},
        {"13020000253", {u8"AUG长枪管", NULL, 2, 4176}},
        {"13020000254", {u8"AUG重枪管", NULL, 3, 7144}},
        {"13020000255", {u8"AUG轻枪管", NULL, 3, 6960}},
        {"13020000256", {u8"9x19 SMG超长枪管", NULL, 3, 6960}},
        {"13020000257", {u8"9x19 SMG长枪管", NULL, 3, 6960}},
        {"13020000258", {u8"9x19 SMG重枪管", NULL, 3, 6960}},
        {"13020000259", {u8"9x19 SMG轻枪管", NULL, 3, 6960}},
        {"13020000260", {u8"9x19 SMG短枪管", NULL, 3, 6960}},
        {"13020000276", {u8"AKM长枪管", NULL, 3, 6308}},
        {"13020000277", {u8"AKM重枪管", NULL, 3, 6308}},
        {"13020000278", {u8"AKM短枪管", NULL, 3, 6308}},
        {"13020000279", {u8"AKM轻枪管", NULL, 3, 6308}},
        {"13020000283", {u8"SVD轻枪管", NULL, 3, 18202}},
        {"13020000284", {u8"SKS重枪管", NULL, 2, 6308}},
        {"13020000285", {u8"SKS短枪管", NULL, 2, 6308}},
        {"13020000286", {u8"M14短枪管", NULL, 3, 12701}},
        {"13020000287", {u8"Mini-14短枪管", NULL, 2, 5555}},
        {"13020000288", {u8"CSLR5重枪管", NULL, 2, 5555}},
        {"13020000289", {u8"CSLR5短枪管", NULL, 2, 5555}},
        {"13020000290", {u8"SV98重枪管", NULL, 2, 5555}},
        {"13020000291", {u8"SV98灵巧短枪管", DA13020000291, 3, 19622}},
        {"13020000292", {u8"K416短枪管", NULL, 4, 24768}},
        {"13020000293", {u8"M7短枪管", NULL, 3, 12365}},
        {"13020000294", {u8"M7长枪管2", NULL, 3, 5555}},
        {"13020000295", {u8"P90轻枪管", NULL, 3, 15168}},
        {"13020000296", {u8"K416轻枪管改款", NULL, 3, 5555}},
        {"13020000297", {u8"K416轻枪管2", NULL, 3, 5555}},
        {"13020000298", {u8"MP-45长枪管2", NULL, 3, 5555}},
        {"13020000299", {u8"UZI重枪管2", NULL, 3, 5555}},
        {"13020000300", {u8"P90短枪管2", NULL, 3, 5555}},
        {"13020000301", {u8"M870短枪管", NULL, 3, 5555}},
        {"13020000302", {u8"QSZ92G重枪管", NULL, 3, 5555}},
        {"13020000303", {u8"G18自动枪管", NULL, 3, 8352}},
        {"13020000304", {u8"G18自动长枪管", NULL, 3, 8352}},
        {"13020000305", {u8"93R长枪管", NULL, 2, 2580}},
        {"13020000306", {u8"93R重枪管", NULL, 2, 2580}},
        {"13020000307", {u8"93R轻枪管", NULL, 2, 2580}},
        {"13020000308", {u8"93R短枪管", NULL, 2, 2580}},
        {"13020000309", {u8"93R三点发枪管", NULL, 3, 6720}},
        {"13020000310", {u8"M249长枪管", NULL, 3, 5555}},
        {"13020000311", {u8"M249海湾短枪管", DA13020000311, 3, 25630}},
        {"13020000312", {u8"AUG短枪管", NULL, 3, 5555}},
        {"13020000313", {u8"AUG重枪管2", NULL, 3, 5555}},
        {"13020000314", {u8"AUG长枪管2", NULL, 3, 5555}},
        {"13020000315", {u8"AUG消音枪管", NULL, 3, 5555}},
        {"13020000316", {u8"QBZ95-1重枪管2", NULL, 3, 5555}},
        {"13020000317", {u8"AKM重枪管2-LMG", NULL, 3, 5555}},
        {"13020000318", {u8"AKS-74UX短枪管", NULL, 3, 5555}},
        {"13020000319", {u8"SG552长枪管", NULL, 3, 5555}},
        {"13020000320", {u8"SG552骑士重枪管", DA13020000320, 3, 16544}},
        {"13020000321", {u8"SG552轻枪管", NULL, 3, 5555}},
        {"13020000322", {u8"SG552短枪管", NULL, 3, 5555}},
        {"13020000323", {u8"SG552轻枪管2", NULL, 3, 5555}},
        {"13020000324", {u8"CZ805长枪管", NULL, 3, 5555}},
        {"13020000325", {u8"CZ805重枪管", NULL, 3, 5555}},
        {"13020000326", {u8"CZ805轻枪管", NULL, 3, 5555}},
        {"13020000327", {u8"CZ805短枪管", NULL, 3, 5555}},
        {"13020000328", {u8"SCAR-H长枪管", NULL, 3, 15168}},
        {"13020000329", {u8"SCAR-H重枪管", NULL, 3, 15168}},
        {"13020000330", {u8"SCAR-H轻枪管", NULL, 3, 15168}},
        {"13020000331", {u8"SCAR-H短枪管", NULL, 3, 15168}},
        {"13020000333", {u8"AWM长枪管", NULL, 4, 37840}},
        {"13020000334", {u8"AWM短枪管", NULL, 4, 37840}},
        {"13020000335", {u8"AWM轻枪管", NULL, 4, 37840}},
        {"13020000336", {u8"AWM重枪管", NULL, 4, 37840}},
        {"13020000337", {u8"大狙枪口", NULL, 1, 1}},
        {"13020000338", {u8"G3枪管", NULL, 2, 4322}},
        {"13020000339", {u8"SR25枪管", NULL, 2, 4322}},
        {"13020000340", {u8"SR25CQB枪管", NULL, 6, 960000}},
        {"13020000341", {u8"SR25410mm枪管", NULL, 6, 960000}},
        {"13020000342", {u8"SR25369mm枪管", NULL, 6, 960000}},
        {"13020000343", {u8"SR25610mm枪管", NULL, 6, 960000}},
        {"13020000346", {u8"M4实用短枪管", NULL, 3, 15481}},
        {"13020000347", {u8"AR碳纤维枪管组合", DA13020000347, 2, 11259}},
        {"13020000348", {u8"AR标准枪管组合", DA13020000348, 2, 4599}},
        {"13020000349", {u8"AR加百列长枪管组合", DA13020000349, 3, 25753}},
        {"13020000350", {u8"AR战壕标准枪管组合", DA13020000350, 3, 25623}},
        {"13020000351", {u8"AR特攻短枪管组合", DA13020000351, 3, 25543}},
        {"13020000352", {u8"M4精英战斗枪管组合", NULL, 4, 40345}},
        {"13020000354", {u8"AKM标准枪管组合", DA13020000354, 3, 17807}},
        {"13020000355", {u8"AKM性能枪管组合", DA13020000355, 4, 29285}},
        {"13020000356", {u8"AKM实用标准枪管组合", DA13020000356, 3, 14582}},
        {"13020000357", {u8"AKM实用长枪管组合", DA13020000357, 3, 14576}},
        {"13020000358", {u8"AKM超然长枪管组合", DA13020000358, 3, 25501}},
        {"13020000360", {u8"K416精英重枪管组合", DA13020000360, 3, 20360}},
        {"13020000361", {u8"K416精英重枪管组合", NULL, 4, 45736}},
        {"13020000362", {u8"K416特勤短枪管组合", DA13020000362, 4, 35648}},
        {"13020000364", {u8"AUG实用集成三倍镜枪管", DA13020000364, 3, 21912}},
        {"13020000365", {u8"AUG尖兵标准枪管", DA13020000365, 3, 25649}},
        {"13020000366", {u8"AUG晨零一体消音管", DA13020000366, 4, 51299}},
        {"13020000367", {u8"AUG精英脚架长枪管", DA13020000367, 3, 25691}},
        {"13020000369", {u8"AK12前线长枪管", DA13020000369, 3, 25574}},
        {"13020000370", {u8"AK12精英脚架长枪管", DA13020000370, 3, 25583}},
        {"13020000372", {u8"QBZ95-1实用短枪管", DA13020000372, 2, 9479}},
        {"13020000373", {u8"QBZ95-1长弓枪管组合", DA13020000373, 3, 16509}},
        {"13020000374", {u8"QBZ95-1精英脚架长枪管", NULL, 5, 59063}},
        {"13020000377", {u8"ASh-12长枪管", DA13020000377, 4, 29260}},
        {"13020000378", {u8"ASh-12 歼灭高精长枪管", DA13020000378, 4, 35642}},
        {"13020000379", {u8"ASh-12 CQB短枪管", DA13020000379, 4, 35591}},
        {"13020000381", {u8"M7实用长枪管组合", DA13020000381, 3, 35464}},
        {"13020000382", {u8"M7精英内置消音枪管组合", NULL, 4, 47026}},
        {"13020000383", {u8"M7堤风超长枪管组合", DA13020000383, 4, 74922}},
        {"13020000385", {u8"M14标准枪管", NULL, 4, 27949}},
        {"13020000386", {u8"M14漫游标准枪管", DA13020000386, 3, 35720}},
        {"13020000387", {u8"M14轻语短枪管", DA13020000387, 3, 35511}},
        {"13020000388", {u8"M14洞察超长枪管", DA13020000388, 3, 35770}},
        {"13020000390", {u8"SCARH海狸长枪管", DA13020000390, 3, 25579}},
        {"13020000391", {u8"SCARH实用标准枪管", DA13020000391, 3, 14616}},
        {"13020000392", {u8"SCARH零式短枪管", DA13020000392, 3, 25579}},
        {"13020000394", {u8"G3守卫标准枪管组合", DA13020000394, 3, 16431}},
        {"13020000396", {u8"SR25新星超长枪管", DA13020000396, 4, 35691}},
        {"13020000397", {u8"SR25追风长枪管", DA13020000397, 4, 35784}},
        {"13020000398", {u8"SR25瞬息短枪管", DA13020000398, 4, 35616}},
        {"13020000399", {u8"sr25实用内置消音枪管", NULL, 5, 64313}},
        {"13020000401", {u8"svd标准枪管", NULL, 3, 9872}},
        {"13020000402", {u8"svd实用长枪管", DA13020000402, 3, 13228}},
        {"13020000403", {u8"SVD黑刺超长枪管", DA13020000403, 3, 23050}},
        {"13020000405", {u8"sks实用标准枪管", NULL, 3, 14025}},
        {"13020000406", {u8"SKS截断标准枪管", DA13020000406, 4, 37434}},
        {"13020000407", {u8"SKS瞬息超长枪管", DA13020000407, 4, 37514}},
        {"13020000410", {u8"VSS海啸长枪管组合", DA13020000410, 4, 71562}},
        {"13020000414", {u8"PKM壕战短枪管", DA13020000414, 3, 25630}},
        {"13020000415", {u8"PKM实用长枪管", DA13020000415, 4, 25512}},
        {"13020000416", {u8"PKM地平线重枪管", DA13020000416, 3, 25692}},
        {"13020000417", {u8"PKM精英长枪管", DA13020000417, 4, 30426}},
        {"13020000419", {u8"Vector导轨枪管组合", DA13020000419, 3, 20263}},
        {"13020000420", {u8"Vector堡垒重枪管组合", DA13020000420, 4, 71515}},
        {"13020000421", {u8"Vector长剑超长枪管组合", DA13020000421, 4, 35525}},
        {"13020000423", {u8"SMG45实用重枪管", DA13020000423, 2, 11114}},
        {"13020000424", {u8"SMG长弩超长枪管", DA13020000424, 3, 19468}},
        {"13020000425", {u8"SMG45竹鼠短枪管", DA13020000425, 3, 19476}},
        {"13020000427", {u8"MP5性能枪管组合", DA13020000427, 3, 18899}},
        {"13020000428", {u8"MP5战术枪管组合", DA13020000428, 3, 18913}},
        {"13020000429", {u8"MP5隐蔽短枪管组合", DA13020000429, 3, 16501}},
        {"13020000430", {u8"MP5斥候长枪管组合", DA13020000430, 3, 16575}},
        {"13020000432", {u8"UZI竞赛性能长枪管", DA13020000432, 2, 8007}},
        {"13020000433", {u8"UZI突击标准枪管", DA13020000433, 2, 8074}},
        {"13020000434", {u8"UZI军需长枪管", DA13020000434, 2, 8058}},
        {"13020000435", {u8"UZI实用超长枪管", NULL, 3, 10589}},
        {"13020000437", {u8"野牛伞兵短枪管", DA13020000437, 3, 12232}},
        {"13020000438", {u8"野牛打击者标准枪管", DA13020000438, 3, 12267}},
        {"13020000439", {u8"野牛刀锋超长枪管", DA13020000439, 3, 12223}},
        {"13020000441", {u8"AWM天际线长枪管", DA13020000441, 4, 35567}},
        {"13020000443", {u8"M700一体消音管", DA13020000443, 4, 51019}},
        {"13020000444", {u8"M700平流层长枪管", DA13020000444, 3, 25623}},
        {"13020000446", {u8"CSLR5精英超长枪管", NULL, 5, 63113}},
        {"13020000448", {u8"S12K实用短枪管组合", DA13020000448, 2, 11082}},
        {"13020000449", {u8"S12K防御者短枪管组合", DA13020000449, 4, 27776}},
        {"13020000450", {u8"S12K实用长枪管组合", DA13020000450, 2, 11091}},
        {"13020000451", {u8"S12K破阵长枪管组合", DA13020000451, 4, 27702}},
        {"13020000453", {u8"M1014断点枪管", DA13020000453, 3, 22999}},
        {"13020000456", {u8"G18冲击长枪管", DA13020000456, 2, 7248}},
        {"13020000458", {u8"左轮实用短管", DA13020000458, 2, 3025}},
        {"13020000459", {u8"左轮实用长管", DA13020000459, 2, 3013}},
        {"13020000461", {u8"沙鹰膛线长枪管", DA13020000461, 2, 6593}},
        {"13020000462", {u8"沙鹰竞技枪管", DA13020000462, 2, 6574}},
        {"13020000464", {u8"93R实用长枪管", DA13020000464, 2, 3383}},
        {"13020000465", {u8"93R实用重枪管", DA13020000465, 2, 3397}},
        {"13020000466", {u8"93R实用轻枪管", DA13020000466, 2, 3381}},
        {"13020000467", {u8"93R远射超长枪管", DA13020000467, 2, 5968}},
        {"13020000468", {u8"AKS-74U实用短枪管组合", DA13020000468, 2, 8052}},
        {"13020000469", {u8"AKS-74U实用标准枪管组合", NULL, 2, 8824}},
        {"13020000470", {u8"AKS-74U实用长枪管组合", NULL, 2, 8866}},
        {"13020000472", {u8"P90重攻长枪管", DA13020000472, 3, 25733}},
        {"13020000473", {u8"P90猎豹重枪管", DA13020000473, 3, 25614}},
        {"13020000474", {u8"MP5SD特勤一体消音枪管", DA13020000474, 4, 32984}},
        {"13020000476", {u8"G17轻量化枪管", DA13020000476, 2, 3202}},
        {"13020000477", {u8"G17战术重枪管", DA13020000477, 2, 3211}},
        {"13020000483", {u8"G3飓风短枪管组合", DA13020000483, 3, 16431}},
        {"13020000484", {u8".357左轮逐风者枪管", DA13020000484, 2, 5294}},
        {"13020000485", {u8".357左轮逐风者长枪管", DA13020000485, 2, 5276}},
        {"13020000486", {u8"G3加强长枪管组合", DA13020000486, 3, 16431}},
        {"13020000487", {u8"R93轻盈短枪管", DA13020000487, 3, 25510}},
        {"13020000488", {u8"R93裂变长枪管", DA13020000488, 3, 25510}},
        {"13020000489", {u8"Mini-14增强枪管", DA13020000489, 3, 14788}},
        {"13020000490", {u8"AKM海狸枪管组合", DA13020000490, 3, 25507}},
        {"13020000491", {u8"AKM海狸长枪管组合", DA13020000491, 3, 25507}},
        {"13020000492", {u8"K416A8枪管组合", DA13020000492, 4, 35648}},
        {"13020000493", {u8"K416A8长枪管组合", DA13020000493, 4, 35648}},
        {"13020000494", {u8"M870扩容枪管", DA13020000494, 2, 3201}},
        {"13020000496", {u8"G3导轨枪管", NULL, 1, 0}},
        {"13020000498", {u8"MP7蜂刺长枪管组合", DA13020000498, 4, 35711}},
        {"13020000499", {u8"MP7增强枪管组合", DA13020000499, 3, 20266}},
        {"13020000500", {u8"MP7狼牙轻枪管", DA13020000500, 4, 35500}},
        {"13020000503", {u8"SCAR-H射手枪管", NULL, 1, 0}},
        {"13020000504", {u8"R93碳纤维枪管", NULL, 1, 0}},
        {"13020000505", {u8"QBZ95战术枪管", DA13020000505, 2, 9397}},
        {"13020000506", {u8"勇士战术枪管", DA13020000506, 3, 16460}},
        {"13020000507", {u8"勇士海狸枪管", DA13020000507, 3, 16473}},
        {"13020000508", {u8"93R战术枪管", DA13020000508, 2, 5918}},
        {"13020000509", {u8"SG552战术长枪管", DA13020000509, 4, 0}},
        {"13020000510", {u8"R93长枪管", NULL, 4, 0}},
        {"13020000511", {u8"SCAR-H短枪管", NULL, 4, 0}},
        {"13020000512", {u8"G3平台神射枪管组合", DA13020000512, 4, 35567}},
        {"13020000513", {u8"新式雪豹短枪管", DA13020000513, 3, 19184}},
        {"13020000514", {u8"新式蛟龙战术长枪管", DA13020000514, 3, 19184}},
        {"13020000515", {u8"M700猎食军规枪管", DA13020000515, 3, 25510}},
        {"13020000518", {u8"M7灵蜥短枪管", DA13020000518, 4, 35648}},
        {"13020000519", {u8"M1911夜鹰战术枪管", DA13020000519, 2, 6593}},
        {"13020000520", {u8"M250侍卫短枪管", DA13020000520, 4, 35618}},
        {"13020000521", {u8"M249追击者短枪管", NULL, 4, 35457}},
        {"13020000522", {u8"SR-3M铸钢战术枪管", DA13020000522, 3, 25523}},
        {"13020000523", {u8"SMG45裂变长枪管", DA13020000523, 3, 20550}},
        {"13020000524", {u8"M250钛金长枪管", DA13020000524, 4, 35642}},
        {"13020000527", {u8"SR25短枪管", DA13020000527, 0, 2}},
        {"13020000528", {u8"QSZ92G响尾蛇战术枪管", DA13020000528, 2, 3211}},
        {"13020000529", {u8"QJB201新式獠牙短枪管", DA13020000529, 4, 25630}},
        {"13020000530", {u8"QJB201新式重锤战术枪管", DA13020000530, 4, 25647}},
        {"13020000531", {u8"QCQ171新式狡兔短枪管组合", DA13020000531, 4, 25630}},
        {"13020000532", {u8"QCQ171新式红缨战术长枪管", DA13020000532, 4, 25647}},
        {"13020000533", {u8"QCQ171新式渗透一体消音枪管", DA13020000533, 4, 51019}},
        {"13020000539", {u8"725双管霰弹枪拦截者截短枪管", DA13020000539, 3, 20801}},
        {"13020000541", {u8"K437断刃短枪管组合", DA13020000541, 4, 35618}},
        {"13020000543", {u8"K437长矛手长枪管组合", DA13020000543, 4, 74848}},
        {"13020000546", {u8"K437特攻一体消音枪管", DA13020000546, 4, 70902}},
        {"13020000550", {u8"725双管霰弹枪鹰隼长枪管", DA13020000550, 4, 27753}},
        {"13020000552", {u8"KC17长剑枪管", DA13020000552, 4, 25510}},
        {"13020000553", {u8"KC17短刃枪管", DA13020000553, 4, 25647}},
        {"13020000554", {u8"KC17影舞者消音", DA13020000554, 4, 51260}},
        {"13020000556", {u8"杠杆式步枪猎鹿人枪管", DA13020000556, 4, 16431}},
        {"13020000557", {u8"杠杆式步枪拓荒者枪管", DA13020000557, 4, 16520}},
        {"13020000559", {u8"MK47余烬枪管", DA13020000559, 4, 71236}},
        {"13020000560", {u8"MK47鏖战枪管", DA13020000560, 4, 71236}},
        {"13020000561", {u8"AS Val刺客高级枪管", DA13020000561, 4, 71236}},
        {"13020000563", {u8"MK4击剑手枪管", DA13020000563, 4, 25630}},
        {"13020000564", {u8"MK4深空镀铬枪管", DA13020000564, 4, 25630}},
        {"13020000568", {u8"MP7月影镀铬枪管", DA13020000568, 4, 35618}},
        {"13020000569", {u8"ASh-12战斧重型枪管", DA13020000569, 4, 35618}},
        {"13020000570", {u8"SG552猎犬轻型枪管", DA13020000570, 4, 16509}},
        {"13020000572", {u8"MCX LT猎手枪管", DA13020000572, 3, 19223}},
        {"13020000573", {u8"MCX LT焰魂枪管", DA13020000573, 4, 25630}},
        {"13020000578", {u8"FS-12剑冢长枪管", DA13020000578, 3, 16158}},
        {"13020000579", {u8"P90长弓精钢枪管", DA13020000579, 3, 51260}},
        {"13020000581", {u8"AR战壕标准枪管组合", NULL, 0, 0}},
        {"13020000582", {u8"AR加百列长枪管组合", NULL, 0, 0}},
        {"13020000584", {u8"AR碳纤维枪管组合", NULL, 0, 0}},
        {"13020000586", {u8"SCARH海狸长枪管", NULL, 0, 0}},
        {"13020000590", {u8"HVK链锯套件", DA13020000590, 4, 76941}},
        {"13020000591", {u8"短吻鳄枪管组合", DA13020000591, 4, 32056}},
        {"13020000592", {u8"AR57激流超长枪管", DA13020000592, 3, 35642}},
        {"13020000593", {u8"夜莺一体消音组合", DA13020000593, 4, 35618}},
        {"13020000594", {u8"沙漠之鹰镂空竞赛套件", DA13020000594, 4, 6604}},
        {"13020000595", {u8"HVK格斗套件", DA13020000595, 4, 106855}},
        {"13020000599", {u8"SVCH碳纤长枪管", DA13020000599, 4, 35642}},
        {"13020000600", {u8"SVCH精工短枪管", DA13020000600, 3, 35618}},
        {"13020000601", {u8"RM277重型一体枪管", DA13020000601, 4, 51260}},
        {"13020000602", {u8"RM277鲸鲨枪管组合", DA13020000602, 4, 32038}},
        {"13020000603", {u8"HVK双发套件", DA13020000603, 4, 71236}},
        {"13020000607", {u8"汤姆逊精工长枪管", DA13020000607, 4, 50464}},
        {"13020000608", {u8"汤姆逊一体冲锋枪管", DA13020000608, 4, 32780}},
        {"13020000615", {u8"MDR.308渗透者短枪管", DA13020000615, 3, 35618}},
        {"13020000616", {u8"MDR.308对峙者长枪管", DA13020000616, 4, 35642}},
        {"13020000625", {u8"HVK斗牛无托套件", NULL, 4, 51019}},
        {"13020000627", {u8"HVK变膛压枪管套件", DA13020000627, 4, 0}},
        {"13020000628", {u8"AN94突击步枪重载缓冲长枪管", NULL, 4, 25510}},
        {"13020000629", {u8"AN94突击步枪速释短枪管", NULL, 4, 25647}},
        {"13020000630", {u8"M3通用机枪异形重型枪管", DA13020000630, 4, 0}},
        {"13020000631", {u8"M3通用机枪镂空轻型枪管", DA13020000631, 4, 0}},
        {"13030000029", {u8"AR15骨架后握把1级", NULL, 3, 3661}},
        {"13030000030", {u8"AR15骨架后握把2级", NULL, 4, 13440}},
        {"13030000031", {u8"AR15平直后握把1级", NULL, 3, 3661}},
        {"13030000032", {u8"AR15平直后握把2级", NULL, 4, 13440}},
        {"13030000033", {u8"AR15人体工程后握把1级", NULL, 3, 3661}},
        {"13030000034", {u8"AR15人体工程后握把2级", NULL, 4, 13440}},
        {"13030000035", {u8"AR15狙击后握把1级", NULL, 3, 3661}},
        {"13030000036", {u8"AR15狙击后握把2级", NULL, 4, 13440}},
        {"13030000037", {u8"AK骨架后握把1级", NULL, 3, 2803}},
        {"13030000038", {u8"AK骨架后握把2级", NULL, 3, 7812}},
        {"13030000039", {u8"AK平直后握把1级", NULL, 3, 2803}},
        {"13030000040", {u8"AK平直后握把2级", NULL, 3, 7812}},
        {"13030000041", {u8"AK人体工程后握把1级", NULL, 3, 2803}},
        {"13030000042", {u8"AK人体工程后握把2级", NULL, 3, 7812}},
        {"13030000043", {u8"AK狙击后握把1级", NULL, 3, 2803}},
        {"13030000044", {u8"AK狙击后握把2级", NULL, 3, 7812}},
        {"13030000045", {u8"QSZ92G平直后握把1级", NULL, 2, 901}},
        {"13030000046", {u8"QSZ92G平直后握把2级", NULL, 3, 2765}},
        {"13030000047", {u8"QSZ92G人体工程后握把1级", NULL, 2, 901}},
        {"13030000048", {u8"QSZ92G人体工程后握把2级", NULL, 3, 2765}},
        {"13030000049", {u8"G18平直后握把Mk1", NULL, 2, 2016}},
        {"13030000050", {u8"G18平直后握把Mk2", NULL, 3, 6696}},
        {"13030000051", {u8"G18人体工程后握把Mk1", NULL, 2, 2016}},
        {"13030000052", {u8"G18人体工程后握把Mk2", NULL, 3, 6696}},
        {"13030000053", {u8"沙漠之鹰平直后握把Rate-1", NULL, 2, 2002}},
        {"13030000054", {u8"沙漠之鹰平直后握把Rate-2", NULL, 3, 6437}},
        {"13030000055", {u8"沙漠之鹰人体工程后握把Rate-1", NULL, 2, 2002}},
        {"13030000056", {u8"沙漠之鹰人体工程后握把Rate-2", NULL, 3, 6437}},
        {"13030000057", {u8"左轮人体工程后握把1级", NULL, 2, 968}},
        {"13030000058", {u8"左轮人体工程后握把2级", NULL, 3, 3132}},
        {"13030000059", {u8"左轮狙击后握把1级", NULL, 2, 968}},
        {"13030000060", {u8"左轮狙击后握", DA13030000060, 2, 3011}},
        {"13030000065", {u8"UZI平直后握把Mk1", NULL, 1, 856}},
        {"13030000066", {u8"UZI平直后握把Mk2", NULL, 3, 2784}},
        {"13030000067", {u8"UZI人体工程后握把Mk1", NULL, 1, 856}},
        {"13030000068", {u8"UZI人体工程后握把Mk2", NULL, 3, 2784}},
        {"13030000070", {u8"伯奈利M4一体式后握把", NULL, 2, 3080}},
        {"13030000071", {u8"伯奈利M4无托后握把", NULL, 3, 4060}},
        {"13030000077", {u8"SVD一体后握把", NULL, 3, 16896}},
        {"13030000085", {u8"AUG骨架后握把", NULL, 3, 5555}},
        {"13030000086", {u8"AUG平直后握把", NULL, 3, 5555}},
        {"13030000087", {u8"AUG人体工程后握把", NULL, 3, 5555}},
        {"13030000088", {u8"AUG狙击后握把", NULL, 3, 5555}},
        {"13030000089", {u8"CZ805骨架后握把", NULL, 3, 5555}},
        {"13030000090", {u8"CZ805平直后握把", NULL, 3, 5555}},
        {"13030000091", {u8"CZ805人体工程后握把", NULL, 3, 5555}},
        {"13030000092", {u8"CZ805狙击后握把", NULL, 3, 5555}},
        {"13030000093", {u8"P90骨架后握把", NULL, 3, 3764}},
        {"13030000094", {u8"P90平直后握把", NULL, 3, 3764}},
        {"13030000095", {u8"P90人体工程后握把", NULL, 3, 3764}},
        {"13030000096", {u8"P90狙击后握把", NULL, 3, 3764}},
        {"13030000097", {u8"Vector骨架后握把", NULL, 3, 7213}},
        {"13030000098", {u8"Vector平直后握把", NULL, 3, 7213}},
        {"13030000099", {u8"Vector人体工程后握把", NULL, 3, 7213}},
        {"13030000100", {u8"Vector狙击后握把", NULL, 3, 7213}},
        {"13030000101", {u8"93R骨架后握把", NULL, 2, 1613}},
        {"13030000102", {u8"93R平直后握把", NULL, 2, 1613}},
        {"13030000103", {u8"93R人体工程后握把", NULL, 2, 1613}},
        {"13030000104", {u8"93R狙击后握把", NULL, 2, 1613}},
        {"13030000105", {u8"大狙后握把", NULL, 1, 1}},
        {"13030000106", {u8"G3后握把", DA13030000106, 4, 17300}},
        {"13030000107", {u8"SR25后握把", NULL, 2, 4322}},
        {"13030000108", {u8"CQR一体后握枪托", NULL, 6, 960000}},
        {"13030000109", {u8"416实用后握把", DA13030000109, 2, 3210}},
        {"13030000110", {u8"M7稳定后握把", DA13030000110, 2, 3219}},
        {"13030000111", {u8"幻影后握把", DA13030000111, 4, 35535}},
        {"13030000112", {u8"侵袭后握把", DA13030000112, 4, 19288}},
        {"13030000113", {u8"飓风D-1后握把", DA13030000113, 3, 9459}},
        {"13030000114", {u8"射手D-2后握把", DA13030000114, 3, 9465}},
        {"13030000115", {u8"禁区一体枪托", DA13030000115, 4, 51456}},
        {"13030000116", {u8"稳定AK后握把", NULL, 4, 14238}},
        {"13030000117", {u8"实用AK后握把", DA13030000117, 3, 9417}},
        {"13030000118", {u8"精英AK后握把", NULL, 4, 11797}},
        {"13030000119", {u8"战术AK后握把", NULL, 4, 22980}},
        {"13030000120", {u8"勇士AK后握把", NULL, 4, 24800}},
        {"13030000121", {u8"射手AK后握把", DA13030000121, 3, 9463}},
        {"13030000122", {u8"稳定AK后握把", DA13030000122, 3, 9410}},
        {"13030000123", {u8"svd木质一体", NULL, 3, 13000}},
        {"13030000124", {u8"svd聚合物一体枪托", DA13030000124, 4, 26297}},
        {"13030000125", {u8"VSS精英一体枪托", DA13030000125, 4, 71070}},
        {"13030000126", {u8"SR3下沉桥接后握枪托", NULL, 5, 64248}},
        {"13030000127", {u8"XK防滑纹后握", DA13030000127, 2, 5447}},
        {"13030000128", {u8"XK橡胶套后握", DA13030000128, 2, 5453}},
        {"13030000129", {u8"XK竞技后握", DA13030000129, 3, 7246}},
        {"13030000130", {u8"沙鹰竞技后握", DA13030000130, 2, 4941}},
        {"13030000131", {u8"M9黑色均衡后握", DA13030000131, 2, 4464}},
        {"13030000132", {u8"M9木色稳定后握", DA13030000132, 2, 4458}},
        {"13030000133", {u8"M9肉色操控后握", DA13030000133, 2, 4444}},
        {"13030000157", {u8"AK一体后握", NULL, 5, 67982}},
        {"13030000164", {u8"MP7平衡后握把", DA13030000164, 4, 35531}},
        {"13030000165", {u8"MP7稳固后握把", DA13030000165, 4, 35538}},
        {"13030000166", {u8"AR重塔握把", DA13030000166, 4, 17798}},
        {"13030000167", {u8"AK重塔握把", DA13030000167, 4, 17765}},
        {"13030000168", {u8"AK镂空握把", DA13030000168, 4, 35659}},
        {"13030000169", {u8"RK3后握把", DA13030000169, 4, 19178}},
        {"13030000170", {u8"天蝎座后握把", DA13030000170, 4, 35618}},
        {"13030000171", {u8"PSG-1后握把", DA13030000171, 3, 12431}},
        {"13030000172", {u8"G3镂空握把", DA13030000172, 4, 16469}},
        {"13030000174", {u8".357左轮逐风者后握把", DA13030000174, 2, 5270}},
        {"13030000178", {u8"共振二代一体枪托", DA13030000178, 4, 51141}},
        {"13030000180", {u8"新式尖兵轻型握把", DA13030000180, 4, 19176}},
        {"13030000181", {u8"新式侍剑重型握把", DA13030000181, 4, 19222}},
        {"13030000184", {u8"SVD握把转接", DA13030000184, 2, 3295}},
        {"13030000185", {u8"M1911夜鹰战术后握把", DA13030000185, 2, 4952}},
        {"13030000187", {u8"AR MOE后握把", DA13030000187, 3, 19222}},
        {"13030000189", {u8"兵锋新式握把", DA13030000189, 4, 19222}},
        {"13030000191", {u8"模块化AR后握把", DA13030000191, 4, 22261}},
        {"13030000194", {u8"侍卫稳固后握把", DA13030000194, 4, 16509}},
        {"13030000198", {u8"M249蝎尾握把", DA13030000198, 4, 25572}},
        {"13030000205", {u8"SVCH风影轻质握把", DA13030000205, 4, 35531}},
        {"13030000207", {u8"SVCH星象稳固握把", DA13030000207, 4, 35508}},
        {"13030000210", {u8"汤姆逊木制防滑纹后握", DA13030000210, 2, 9525}},
        {"13030000212", {u8"汤姆逊聚合物后握把", DA13030000212, 3, 40391}},
        {"13030000213", {u8"汤姆逊人体工学后握把", DA13030000213, 4, 40344}},
        {"13040000003", {u8"狙击枪托2级", NULL, 3, 13522}},
        {"13040000006", {u8"闪电导轨枪托", DA13040000006, 3, 19210}},
        {"13040000007", {u8"影袭导轨枪托", DA13040000007, 4, 35713}},
        {"13040000009", {u8"核心导轨枪托", DA13040000009, 2, 9431}},
        {"13040000021", {u8"PKM骨架枪托2级", NULL, 3, 13522}},
        {"13040000022", {u8"骨架枪托2级改款", NULL, 3, 12615}},
        {"13040000023", {u8"稳固枪托3级", NULL, 4, 41040}},
        {"13040000025", {u8"平衡枪托2级", NULL, 3, 13522}},
        {"13040000038", {u8"M1014稳固枪托2级", DA13040000038, 3, 13522}},
        {"13040000040", {u8"PKM平衡枪托3级", NULL, 4, 41040}},
        {"13040000041", {u8"狙击枪托3级", NULL, 4, 41040}},
        {"13040000042", {u8"稳固枪托2级风格款", NULL, 3, 12615}},
        {"13040000043", {u8"狙击枪托2级改款", NULL, 3, 13522}},
        {"13040000044", {u8"稳固枪托1级", NULL, 2, 4805}},
        {"13040000045", {u8"狙击枪托1级", NULL, 2, 4578}},
        {"13040000046", {u8"骨架枪托1级", NULL, 2, 4578}},
        {"13040000047", {u8"平衡枪托2级风格款", NULL, 3, 12615}},
        {"13040000048", {u8"QBZ-17平衡枪托3级", NULL, 4, 41040}},
        {"13040000049", {u8"QBZ-17稳固枪托3级", NULL, 5, 60480}},
        {"13040000050", {u8"平衡枪托2级改款", NULL, 3, 13522}},
        {"13040000051", {u8"稳固枪托2级改款", NULL, 3, 12615}},
        {"13040000055", {u8"平衡枪托3级", NULL, 4, 41040}},
        {"13040000056", {u8"骨架枪托3级", NULL, 5, 60480}},
        {"13040000063", {u8"QBZ95-1一体式枪托", NULL, 3, 13392}},
        {"13040000064", {u8"MP5K折叠枪托", NULL, 3, 8352}},
        {"13040000065", {u8"MP5伸缩枪托", NULL, 3, 8352}},
        {"13040000066", {u8"AK Tabuk枪托", NULL, 3, 13522}},
        {"13040000067", {u8"AK骨架枪托", NULL, 3, 13522}},
        {"13040000069", {u8"VSS枪托", NULL, 3, 11000}},
        {"13040000072", {u8"ASh-12骨架枪托", NULL, 4, 26725}},
        {"13040000073", {u8"ASh-12狙击枪托", NULL, 3, 10010}},
        {"13040000074", {u8"S12K撞火枪托", NULL, 3, 8237}},
        {"13040000075", {u8"UZI木质枪托", NULL, 3, 5492}},
        {"13040000087", {u8"QBZ95-1骨架枪托", NULL, 3, 3480}},
        {"13040000088", {u8"QBZ95-1稳固枪托", NULL, 3, 3480}},
        {"13040000089", {u8"QBZ95-1平衡枪托", NULL, 3, 3480}},
        {"13040000090", {u8"QBZ95-1狙击枪托", NULL, 3, 3480}},
        {"13040000091", {u8"SG552枪托尾盖", DA13040000091, 2, 3310}},
        {"13040000092", {u8"SMG45枪托尾盖", DA13040000092, 2, 3298}},
        {"13040000093", {u8"AUG平衡枪托", NULL, 3, 5555}},
        {"13040000094", {u8"AUG狙击枪托", NULL, 3, 5555}},
        {"13040000095", {u8"P90骨架枪托", NULL, 3, 8090}},
        {"13040000096", {u8"P90稳固枪托", NULL, 3, 8090}},
        {"13040000097", {u8"P90平衡枪托", NULL, 3, 8090}},
        {"13040000098", {u8"P90狙击枪托", NULL, 3, 8090}},
        {"13040000099", {u8"大狙枪托", NULL, 1, 1}},
        {"13040000100", {u8"G3枪托", DA13040000100, 3, 13180}},
        {"13040000101", {u8"SR25枪托", NULL, 2, 4322}},
        {"13040000102", {u8"M1014收缩托", NULL, 6, 960000}},
        {"13040000103", {u8"VectorSTRIKER一体枪托", NULL, 6, 960000}},
        {"13040000104", {u8"实用稳定枪托", DA13040000104, 2, 3213}},
        {"13040000105", {u8"实用战术枪托", DA13040000105, 2, 7225}},
        {"13040000106", {u8"实用轻型枪托", DA13040000106, 2, 3202}},
        {"13040000107", {u8"枢机稳固枪托", DA13040000107, 3, 19162}},
        {"13040000108", {u8"侵掠核心枪托", DA13040000108, 3, 17932}},
        {"13040000109", {u8"精英轻型枪托", DA13040000109, 3, 14161}},
        {"13040000110", {u8"UR特种战术枪托", DA13040000110, 4, 35635}},
        {"13040000111", {u8"416-C伸缩枪托", DA13040000111, 4, 35666}},
        {"13040000112", {u8"416轻型枪托", DA13040000112, 3, 19269}},
        {"13040000113", {u8"416稳固枪托", DA13040000113, 3, 19199}},
        {"13040000114", {u8"M16A4稳定枪托", DA13040000114, 2, 9968}},
        {"13040000115", {u8"AKS-74U标准木制枪托", NULL, 3, 13000}},
        {"13040000116", {u8"AK聚合物枪托", DA13040000116, 2, 3213}},
        {"13040000117", {u8"AK折叠枪托", DA13040000117, 2, 11776}},
        {"13040000118", {u8"PT1特种枪托", DA13040000118, 4, 35680}},
        {"13040000119", {u8"AK骨架枪托", DA13040000119, 2, 3204}},
        {"13040000120", {u8"AKTabuk枪托", NULL, 3, 19582}},
        {"13040000121", {u8"ASh-12骨架枪托", DA13040000121, 4, 71534}},
        {"13040000122", {u8"ASh-12狙击枪托", DA13040000122, 4, 71488}},
        {"13040000123", {u8"Vector共振一体式枪托", DA13040000123, 4, 71091}},
        {"13040000124", {u8"狙击枪托2级", NULL, 4, 29750}},
        {"13040000125", {u8"狙击枪托3级", NULL, 4, 29750}},
        {"13040000126", {u8"SVM狙击托", NULL, 5, 59063}},
        {"13040000127", {u8"MP5尾盖", DA13040000127, 2, 3295}},
        {"13040000128", {u8"G3伸缩枪托", DA13040000128, 2, 3221}},
        {"13040000129", {u8"MP5K折叠枪托", DA13040000129, 2, 11781}},
        {"13040000130", {u8"UZI枪托", DA13040000130, 2, 4613}},
        {"13040000131", {u8"迷你UZI枪托", NULL, 3, 5672}},
        {"13040000132", {u8"1014伸缩托（展开）", DA13040000132, 3, 25403}},
        {"13040000133", {u8"1014伸缩托（折叠）", DA13040000133, 3, 25467}},
        {"13040000134", {u8"1014固定枪托", DA13040000134, 3, 17308}},
        {"13040000135", {u8"S12K撞火枪托", DA13040000135, 3, 13894}},
        {"13040000136", {u8"Vectorstriker套件", NULL, 4, 40000}},
        {"13040000137", {u8"M249精英骨架枪托", DA13040000137, 4, 28832}},
        {"13040000138", {u8"M249尾盖", DA13040000138, 2, 5147}},
        {"13040000139", {u8"PKM泽宁特枪托", DA13040000139, 3, 25549}},
        {"13040000152", {u8"QBZ95-1高级一体托", NULL, 5, 40000}},
        {"13040000167", {u8"枢机先进战斗枪托", DA13040000167, 3, 25533}},
        {"13040000172", {u8"AK枪托尾盖", DA13040000172, 2, 1614}},
        {"13040000173", {u8"Vector枪托尾盖", DA13040000173, 3, 7115}},
        {"13040000176", {u8"M14EBR枪托", DA13040000176, 3, 35506}},
        {"13040000177", {u8"PRS3枪托", DA13040000177, 4, 19162}},
        {"13040000178", {u8".357左轮逐风者枪托", DA13040000178, 2, 5272}},
        {"13040000179", {u8"M4缓冲托芯", DA13040000179, 2, 5119}},
        {"13040000181", {u8"PT3死士枪托", DA13040000181, 4, 35725}},
        {"13040000182", {u8"AK19枪托", DA13040000182, 3, 19147}},
        {"13040000183", {u8"MRGS镂空枪托", DA13040000183, 4, 35489}},
        {"13040000184", {u8"影袭托芯枪托", DA13040000184, 4, 35598}},
        {"13040000185", {u8"骨架狙击枪托", DA13040000185, 3, 17303}},
        {"13040000186", {u8"CQR2代枪托", NULL, 1, 51456}},
        {"13040000189", {u8"G3稳定枪托", DA13040000189, 2, 11763}},
        {"13040000190", {u8"MP5伸缩枪托", DA13040000190, 2, 9433}},
        {"13040000193", {u8"SCAR-H枪托尾盖", DA13040000193, 2, 5144}},
        {"13040000194", {u8"AS Val枪托尾盖", DA13040000194, 3, 7149}},
        {"13040000195", {u8"SR-3M枪托尾盖", DA13040000195, 2, 5144}},
        {"13040000196", {u8"MP7枪托尾盖", DA13040000196, 3, 7149}},
        {"13040000197", {u8"UZI枪托尾盖", DA13040000197, 2, 1614}},
        {"13040000198", {u8"PKM枪托尾盖", DA13040000198, 2, 5144}},
        {"13040000201", {u8"725双管霰弹枪州长短枪托", DA13040000201, 4, 15657}},
        {"13040000202", {u8"725双管霰弹枪守望者枪托", DA13040000202, 4, 15657}},
        {"13040000205", {u8"杠杆式步枪骨架枪托", DA13040000205, 4, 12435}},
        {"13040000206", {u8"杠杆式步枪稳固狙击枪托", DA13040000206, 2, 12437}},
        {"13040000207", {u8"杠杆式步枪无托后握把", DA13040000207, 2, 9478}},
        {"13040000208", {u8"杠杆式步枪运动枪托", DA13040000208, 3, 16590}},
        {"13040000209", {u8"杠杆式步枪战锤战术枪托", DA13040000209, 3, 16593}},
        {"13040000219", {u8"KC17先进战斗枪托", DA13040000219, 4, 13917}},
        {"13040000221", {u8"MK47主宰者后托", DA13040000221, 4, 35800}},
        {"13040000224", {u8"CT增强型后托", DA13040000224, 4, 35800}},
        {"13040000225", {u8"QR高性能后托", DA13040000225, 4, 35800}},
        {"13040000233", {u8"AMR-HT镂空枪托", DA13040000233, 4, 42960}},
        {"13040000234", {u8"锚点导轨后托", DA13040000234, 4, 25761}},
        {"13040000235", {u8"SVCH支点后托", DA13040000235, 4, 35489}},
        {"13040000247", {u8"汤姆逊弧光轻质枪托", DA13040000247, 4, 40351}},
        {"13040000252", {u8"HVK双发后托套件", DA13040000252, 4, 56998}},
        {"13050000003", {u8"AK长精英护木Lv3", NULL, 3, 8813}},
        {"13050000005", {u8"AK短导轨护木Lv1", NULL, 2, 2616}},
        {"13050000006", {u8"AK短精英护木Lv3", NULL, 5, 57888}},
        {"13050000007", {u8"M4短性能护木Lv1", NULL, 2, 2568}},
        {"13050000008", {u8"M4长导轨护木Lv1", NULL, 2, 2568}},
        {"13050000009", {u8"M4短导轨护木Lv1", NULL, 2, 2568}},
        {"13050000011", {u8"MP5短导轨护木Lv1", NULL, 2, 2568}},
        {"13050000018", {u8"M1014短导轨护木Lv1", NULL, 2, 2580}},
        {"13050000019", {u8"SKS长导轨护木Lv1", NULL, 3, 5376}},
        {"13050000020", {u8"P90长导轨护木Lv1", NULL, 2, 4872}},
        {"13050000027", {u8"QBZ-17短导轨护木Lv1", NULL, 2, 2526}},
        {"13050000032", {u8"M4长性能护木Lv1", NULL, 2, 2568}},
        {"13050000033", {u8"M4长性能护木Lv2", NULL, 3, 8410}},
        {"13050000034", {u8"M4长精英护木Lv3改款", NULL, 5, 60480}},
        {"13050000035", {u8"M4短精英护木Lv3", NULL, 5, 60480}},
        {"13050000036", {u8"M4长精英护木Lv3", NULL, 5, 60480}},
        {"13050000038", {u8"AUG短性能护木Lv2", NULL, 3, 5382}},
        {"13050000040", {u8"AUG短导轨护木Lv1", NULL, 1, 861}},
        {"13050000041", {u8"UZI长性能护木Lv2", NULL, 3, 8237}},
        {"13050000042", {u8"UZI短性能护木Lv2", NULL, 3, 8237}},
        {"13050000043", {u8"UZI短精英护木Lv3", NULL, 4, 25920}},
        {"13050000044", {u8"UZI短导轨护木Lv1", NULL, 2, 4004}},
        {"13050000045", {u8"野牛长性能护木Lv2", NULL, 3, 8410}},
        {"13050000053", {u8"QBZ长精英护木Lv3", NULL, 3, 14040}},
        {"13050000054", {u8"QBZ短导轨护木Lv1", NULL, 2, 1926}},
        {"13050000056", {u8"MP5短性能护木Lv2", NULL, 3, 8352}},
        {"13050000057", {u8"MP5长精英护木Lv3", NULL, 4, 28350}},
        {"13050000058", {u8"AK长性能护木Lv2", NULL, 3, 13392}},
        {"13050000059", {u8"AK短性能护木Lv2", NULL, 3, 13392}},
        {"13050000063", {u8"QBZ-17长精英护木Lv3", NULL, 4, 23390}},
        {"13050000064", {u8"QBZ-17短性能护木Lv2", NULL, 3, 11000}},
        {"13050000065", {u8"ASh-12短性能护木Lv2", NULL, 4, 20625}},
        {"13050000066", {u8"ASh-12短导轨护木Lv1", NULL, 2, 3158}},
        {"13050000067", {u8"UZI黑帮消音器", NULL, 2, 4347}},
        {"13050000070", {u8"M7长精英护木Lv3", NULL, 5, 66960}},
        {"13050000071", {u8"M7短精英护木Lv3", NULL, 5, 66960}},
        {"13050000074", {u8"M4短性能护木Lv2", NULL, 3, 8410}},
        {"13050000075", {u8"QBZ短性能护木Lv2", NULL, 3, 6264}},
        {"13050000076", {u8"AK长导轨护木Lv1", NULL, 2, 2616}},
        {"13050000077", {u8"QBZ-17长导轨护木Lv1", NULL, 2, 2612}},
        {"13050000078", {u8"QBZ-17长性能护木Lv2", NULL, 3, 11000}},
        {"13050000079", {u8"QBZ-17短精英护木Lv3", NULL, 4, 23390}},
        {"13050000080", {u8"AK-2035短导轨护木Lv1", NULL, 2, 4234}},
        {"13050000081", {u8"AK-2035长导轨护木Lv1", NULL, 2, 4234}},
        {"13050000082", {u8"AK-2035短性能护木Lv2", NULL, 3, 13911}},
        {"13050000083", {u8"AK-2035长性能护木Lv2", NULL, 3, 13911}},
        {"13050000084", {u8"AK-2035长精英护木Lv3", NULL, 5, 69552}},
        {"13050000085", {u8"MP5长性能护木Lv2-sd", NULL, 3, 8352}},
        {"13050000086", {u8"Vector短导轨护木Lv1", NULL, 1, 772}},
        {"13050000087", {u8"SVD长导轨护木Lv1", NULL, 3, 5568}},
        {"13050000088", {u8"SVD短性能护木Lv2", NULL, 3, 13652}},
        {"13050000089", {u8"M14长导轨护木Lv1", NULL, 3, 5568}},
        {"13050000090", {u8"M14短性能护木Lv2", NULL, 3, 13652}},
        {"13050000091", {u8"M14短精英护木Lv3", NULL, 5, 63072}},
        {"13050000092", {u8"Mini-14长导轨护木Lv1", NULL, 1, 1090}},
        {"13050000093", {u8"Mini-14短性能护木Lv2", NULL, 3, 11913}},
        {"13050000094", {u8"Mini-14短精英护木Lv3", NULL, 4, 27321}},
        {"13050000095", {u8"SKS短性能护木Lv2", NULL, 4, 23472}},
        {"13050000096", {u8"SKS短精英护木Lv3", NULL, 5, 60480}},
        {"13050000097", {u8"PKM短导轨护木Lv1", NULL, 2, 4119}},
        {"13050000098", {u8"M249短导轨护木Lv1", NULL, 3, 10276}},
        {"13050000099", {u8"M1014短性能护木Lv2", NULL, 3, 8352}},
        {"13050000100", {u8"M1014长性能护木Lv2", NULL, 3, 8352}},
        {"13050000101", {u8"M1014长精英护木Lv3", NULL, 4, 28350}},
        {"13050000102", {u8"M870短导轨护木Lv1", NULL, 1, 772}},
        {"13050000103", {u8"M870短性能护木Lv2", NULL, 3, 11000}},
        {"13050000104", {u8"M870短精英护木Lv3", NULL, 4, 30699}},
        {"13050000106", {u8"M700尼龙护木", NULL, 3, 8468}},
        {"13050000116", {u8"SCAR-H导轨护木", NULL, 3, 13652}},
        {"13050000117", {u8"SCAR-H性能护木", NULL, 3, 13652}},
        {"13050000118", {u8"SCAR-H加长导轨护木", NULL, 3, 13652}},
        {"13050000119", {u8"SCAR-H加长性能护木", NULL, 3, 13652}},
        {"13050000120", {u8"K416导轨护木", NULL, 4, 24768}},
        {"13050000121", {u8"K416性能护木", NULL, 4, 24768}},
        {"13050000122", {u8"K416加长导轨护木", NULL, 4, 24768}},
        {"13050000123", {u8"K416加长性能护木", NULL, 4, 24768}},
        {"13050000124", {u8"CZ805导轨护木", NULL, 3, 5555}},
        {"13050000125", {u8"CZ805性能护木", NULL, 3, 5555}},
        {"13050000126", {u8"CZ805加长导轨护木", NULL, 3, 5555}},
        {"13050000127", {u8"CZ805加长性能护木", NULL, 3, 5555}},
        {"13050000128", {u8"SG552导轨护木", NULL, 3, 5555}},
        {"13050000129", {u8"SG552性能护木", NULL, 3, 5555}},
        {"13050000130", {u8"SG552加长导轨护木", NULL, 3, 5555}},
        {"13050000131", {u8"SG552加长性能护木", NULL, 3, 5555}},
        {"13050000132", {u8"SMG45导轨护木", NULL, 3, 5555}},
        {"13050000133", {u8"SMG45性能护木", NULL, 3, 5555}},
        {"13050000134", {u8"SMG45加长导轨护木", NULL, 3, 5555}},
        {"13050000135", {u8"SMG45加长性能护木", NULL, 3, 5555}},
        {"13050000136", {u8"Vector导轨护木", NULL, 4, 24768}},
        {"13050000137", {u8"Vector性能护木", NULL, 4, 24768}},
        {"13050000138", {u8"Vector加长导轨护木", NULL, 4, 24768}},
        {"13050000139", {u8"Vector加长性能护木", NULL, 4, 24768}},
        {"13050000140", {u8"SVD导轨护木", NULL, 4, 23904}},
        {"13050000141", {u8"SVD加长性能护木", NULL, 4, 23904}},
        {"13050000142", {u8"M700加长导轨护木", NULL, 3, 8468}},
        {"13050000143", {u8"M700加长性能护木", NULL, 3, 8468}},
        {"13050000144", {u8"R93导轨护木", NULL, 3, 5555}},
        {"13050000145", {u8"R93性能护木", NULL, 3, 5555}},
        {"13050000146", {u8"R93加长导轨护木", NULL, 3, 5555}},
        {"13050000147", {u8"R93加长性能护木", NULL, 3, 5555}},
        {"13050000148", {u8"AWM导轨护木", NULL, 3, 15456}},
        {"13050000149", {u8"AWM性能护木", NULL, 3, 15456}},
        {"13050000150", {u8"AWM加长导轨护木", NULL, 3, 15456}},
        {"13050000151", {u8"AWM加长性能护木", NULL, 3, 15456}},
        {"13050000152", {u8"SV98导轨护木", NULL, 3, 5555}},
        {"13050000153", {u8"SV98性能护木", NULL, 3, 5555}},
        {"13050000154", {u8"SV98加长导轨护木", NULL, 3, 5555}},
        {"13050000155", {u8"SV98加长性能护木", NULL, 3, 5555}},
        {"13050000160", {u8"CSLR5导轨护木", NULL, 3, 5555}},
        {"13050000161", {u8"CSLR5性能护木", NULL, 3, 5555}},
        {"13050000162", {u8"CSLR5加长导轨护木", NULL, 3, 5555}},
        {"13050000163", {u8"CSLR5加长性能护木", NULL, 3, 5555}},
        {"13050000164", {u8"PKM导轨护木", NULL, 3, 12135}},
        {"13050000165", {u8"PKM性能护木", NULL, 3, 12135}},
        {"13050000166", {u8"PKM加长导轨护木", NULL, 3, 12135}},
        {"13050000167", {u8"PKM加长性能护木", NULL, 3, 12135}},
        {"13050000168", {u8"M249性能护木", NULL, 3, 5555}},
        {"13050000169", {u8"M249加长导轨护木", NULL, 3, 5555}},
        {"13050000170", {u8"M249加长性能护木", NULL, 3, 5555}},
        {"13050000171", {u8"G3护木", NULL, 2, 4322}},
        {"13050000172", {u8"SR25护木", NULL, 2, 4322}},
        {"13050000173", {u8"SR25CQB护木", NULL, 6, 960000}},
        {"13050000174", {u8"SKS竞赛护木", NULL, 6, 960000}},
        {"13050000175", {u8"SKS先进护木", NULL, 6, 960000}},
        {"13050000176", {u8"sks导轨护木", NULL, 6, 960000}},
        {"13050000177", {u8"SKSUTGSOCOM", NULL, 6, 960000}},
        {"13050000178", {u8"SR25精英护木", DA13050000178, 3, 20443}},
        {"13050000180", {u8"Mini-14聚合物枪托", DA13050000180, 2, 8486}},
        {"13050000181", {u8"Mini-14聚合物一体枪托", DA13050000181, 2, 8458}},
        {"13050000182", {u8"Mini-14先进枪身系统", DA13050000182, 3, 14785}},
        {"13050000183", {u8"M14先进枪身系统", DA13050000183, 3, 35624}},
        {"13050000185", {u8"M249性能护木", NULL, 5, 53552}},
        {"13050000186", {u8"M249导轨护木", DA13050000186, 3, 25705}},
        {"13050000187", {u8"MP5精英护木", NULL, 3, 17686}},
        {"13050000188", {u8"M1014导轨护木", DA13050000188, 2, 5538}},
        {"13050000191", {u8"M870导轨护木", DA13050000191, 1, 916}},
        {"13050000233", {u8"M14聚合物一体枪托", DA13050000233, 3, 20319}},
        {"13050000234", {u8"M14导轨一体枪托", DA13050000234, 3, 26798}},
        {"13050000249", {u8"svd聚合物护木", DA13050000249, 3, 13235}},
        {"13050000250", {u8"SVD导轨护木", DA13050000250, 3, 22953}},
        {"13050000253", {u8"SKS竞赛护木", DA13050000253, 1, 0}},
        {"13050000254", {u8"SKS先进护木", DA13050000254, 4, 37611}},
        {"13050000255", {u8"SKS导轨护木", NULL, 1, 0}},
        {"13050000280", {u8"UZI性能护木", DA13050000280, 3, 16051}},
        {"13050000281", {u8"UZI导轨护木", DA13050000281, 2, 8039}},
        {"13050000285", {u8"野牛碳纤维护木", DA13050000285, 2, 8026}},
        {"13050000306", {u8"M700黑色一体枪托", DA13050000306, 3, 14618}},
        {"13050000307", {u8"M700稳定一体枪托", DA13050000307, 3, 14650}},
        {"13050000308", {u8"M700先进枪身系统", DA13050000308, 3, 25623}},
        {"13050000325", {u8"M249脚架护木", DA13050000325, 4, 14702}},
        {"13050000328", {u8"AKS74U导轨下护木", DA13050000328, 3, 8077}},
        {"13050000334", {u8"M700军规护木", DA13050000334, 3, 14618}},
        {"13050000338", {u8"M249军规导轨护木", DA13050000338, 3, 25705}},
        {"13050000370", {u8"SR-25主宰者护木", DA13050000370, 3, 35722}},
        {"13050000381", {u8"FS-12人体工学护木", DA13050000381, 3, 10041}},
        {"13050000402", {u8"SVCH突袭短护木", DA13050000402, 4, 26578}},
        {"13050000403", {u8"SVCH一体式护木", DA13050000403, 3, 79748}},
        {"13050000410", {u8"汤姆逊先进枪身系统", DA13050000410, 4, 70257}},
        {"13050000423", {u8"汤姆逊拓展型护木", DA13050000423, 3, 18819}},
        {"13050000425", {u8"HVK旋风枪身系统", DA13050000425, 4, 53165}},
        {"13050000427", {u8"HVK鼬鼠冲锋枪套件", DA13050000427, 4, 40807}},
        {"13110000001", {u8"佣兵复合瞄具", NULL, 5, 26400}},
        {"13110000002", {u8"DP紧凑反射式瞄具", NULL, 3, 8260}},
        {"13110000003", {u8"HYP狙击瞄具", NULL, 4, 45500}},
        {"13110000004", {u8"CHWS3 全息瞄具", NULL, 4, 19950}},
        {"13110000005", {u8"SRS内红点瞄具", NULL, 3, 8260}},
        {"13110000006", {u8"KP反射式瞄具", NULL, 3, 8260}},
        {"13110000007", {u8"PSO侦察瞄具", NULL, 3, 18200}},
        {"13110000011", {u8"SLX5瞄具", NULL, 5, 26400}},
        {"13110000012", {u8"ACSS瞄具", NULL, 4, 34125}},
        {"13110000013", {u8"COMPM4瞄具", NULL, 4, 19950}},
        {"13110000014", {u8"精密瞄具", NULL, 5, 35200}},
        {"13110000015", {u8"MH1瞄具", NULL, 4, 19950}},
        {"13110000016", {u8"俄制准直", NULL, 5, 35200}},
        {"13110000017", {u8"数码瞄具", NULL, 5, 35200}},
        {"13110000018", {u8"CMORE瞄准镜", DA13110000018, 3, 8260}},
        {"13110000019", {u8"ACOG突击瞄准镜", NULL, 5, 35200}},
        {"13110000020", {u8"全景红点瞄具", NULL, 3, 8260}},
        {"13110000021", {u8"PSO-1加长瞄具", DA13110000021, 3, 9188}},
        {"13110000022", {u8"SeeAll开放瞄具", NULL, 3, 4224}},
        {"13110000023", {u8"UH1全息瞄具", NULL, 4, 19950}},
        {"13110000024", {u8"翻折红点瞄具", DA13110000024, 3, 8260}},
        {"13110000025", {u8"AUG 3x瞄具", DA13110000025, 3, 26950}},
        {"13110000026", {u8"M700瞄准镜6x", NULL, 3, 21611}},
        {"13110000028", {u8"RMR红点", DA13110000028, 3, 4956}},
        {"13110000029", {u8"TJC电子瞄具", NULL, 5, 38500}},
        {"13110000030", {u8"Vortex Venom红点", DA13110000030, 3, 4956}},
        {"13110000031", {u8"Burris Fastfire 3", DA13110000031, 3, 5782}},
        {"13110000032", {u8"AGM多功能瞄具", NULL, 5, 46875}},
        {"13110000033", {u8"Leupold DeltaPoint", DA13110000033, 3, 6608}},
        {"13110000034", {u8"激素枪瞄具", DA13110000034, 3, 5555}},
        {"13110000035", {u8"大狙瞄具", NULL, 1, 1}},
        {"13110000039", {u8"弓箭瞄具", DA13110000039, 1, 1}},
        {"13110000040", {u8"全息瞄准镜", DA13110000040, 2, 5144}},
        {"13110000041", {u8"7XNFcompetition", NULL, 6, 960000}},
        {"13110000042", {u8"俄式准直二倍瞄准镜", DA13110000042, 2, 5145}},
        {"13110000043", {u8"全景红点瞄准镜", DA13110000043, 3, 10239}},
        {"13110000044", {u8"XRO快速反应瞄准镜", DA13110000044, 3, 10223}},
        {"13110000045", {u8"UH1全息瞄具", NULL, 4, 23961}},
        {"13110000046", {u8"反射式瞄准镜", DA13110000046, 2, 5145}},
        {"13110000047", {u8"SLX5", NULL, 5, 56500}},
        {"13110000048", {u8"TJC", NULL, 5, 56500}},
        {"13110000049", {u8"PSO战斗2.5倍瞄准镜", DA13110000049, 3, 13672}},
        {"13110000050", {u8"ACSS瞄具", NULL, 5, 56500}},
        {"13110000051", {u8"HAMR组合瞄准镜", DA13110000051, 4, 28858}},
        {"13110000052", {u8"侦察1.5/5可调瞄准镜", DA13110000052, 4, 31011}},
        {"13110000053", {u8"XCOG突击3.5倍瞄准镜", DA13110000053, 3, 25501}},
        {"13110000054", {u8"M700原厂瞄具", NULL, 5, 88594}},
        {"13110000055", {u8"NF竞赛7倍镜", NULL, 5, 88594}},
        {"13110000056", {u8"光学狙击8倍瞄准镜", DA13110000056, 4, 35683}},
        {"13110000057", {u8"3/7可调倍率狙击镜", DA13110000057, 4, 44484}},
        {"13110000061", {u8"okp-7反射瞄准镜", DA13110000061, 3, 10287}},
        {"13110000062", {u8"微型红点瞄准镜", DA13110000062, 3, 10237}},
        {"13110000063", {u8"战斗红点瞄准镜", DA13110000063, 3, 10239}},
        {"13110000064", {u8"Cobra准直式瞄准镜", DA13110000064, 3, 10223}},
        {"13110000065", {u8"全息二型瞄准镜", DA13110000065, 2, 5132}},
        {"13110000066", {u8"先进热融合全息瞄准镜", DA13110000066, 6, 93542}},
        {"13110000067", {u8"先进白热成像战斗瞄准镜", DA13110000067, 6, 213898}},
        {"13110000068", {u8"八倍先进热成像狙击镜", DA13110000068, 6, 160490}},
        {"13110000069", {u8"LPVO多倍率战斗瞄具", DA13110000069, 4, 26579}},
        {"13110000070", {u8"6/12神射手变倍狙击镜", DA13110000070, 4, 44604}},
        {"13110000071", {u8"3/7 先进热成像狙击镜", DA13110000071, 6, 107038}},
        {"13110000072", {u8"1p-29俄制3倍瞄准镜", DA13110000072, 4, 25725}},
        {"13110000073", {u8"视点3倍瞄准镜", DA13110000073, 4, 25725}},
        {"13110000074", {u8"g33瞄具", NULL, 6, 255421}},
        {"13110000076", {u8"侧置全景红点瞄准镜", DA13110000076, 4, 15989}},
        {"13110000077", {u8"侧置XRO快速反应瞄准镜", DA13110000077, 4, 16014}},
        {"13110000078", {u8"侧置微型红点瞄准镜", DA13110000078, 4, 16035}},
        {"13110000079", {u8"侧置战斗红点瞄准镜", DA13110000079, 4, 16086}},
        {"13110000080", {u8"固定机枪-红点", NULL, 5, 27145}},
        {"13110000081", {u8"PSO狙击8倍瞄准镜", DA13110000081, 2, 10421}},
        {"13110000082", {u8"M157火控光学系统", DA13110000082, 4, 39869}},
        {"13110000085", {u8"AP5000反射式瞄准镜", DA13110000085, 2, 5148}},
        {"13110000087", {u8"Osight微型瞄准镜", DA13110000087, 3, 10237}},
        {"13110000088", {u8"侧置Osight微型瞄准镜", DA13110000088, 4, 16086}},
        {"13110000089", {u8"ACOG精准六倍镜", DA13110000089, 3, 17783}},
        {"13110000090", {u8"M3狙击镜", DA13110000090, 3, 25677}},
        {"13110000091", {u8"灵眼3/7弹道计算狙击镜", DA13110000091, 4, 48042}},
        {"13110000092", {u8"灵眼6/12弹道计算狙击镜", DA13110000092, 4, 48172}},
        {"13110000093", {u8"棱镜通用二倍光学瞄具", DA13110000093, 4, 28798}},
        {"13110000094", {u8"复合弓智能红点", DA13110000094, 4, 0}},
        {"13110000095", {u8"复合弓智能倍镜", DA13110000095, 4, 20478}},
        {"13110000096", {u8"杠杆式步枪守望者狙击镜", DA13110000096, 2, 4711}},
        {"13110000098", {u8"UHX全息瞄准镜", DA13110000098, 4, 8890}},
        {"13110000099", {u8"1p33 2/4倍瞄准镜", DA13110000099, 4, 31103}},
        {"13110000102", {u8"VMX无框瞄具", DA13110000102, 4, 14229}},
        {"13110000104", {u8"复合弓无框瞄具", DA13110000104, 4, 10239}},
        {"13110000105", {u8"APX组合瞄具", NULL, 4, 25651}},
        {"13110000106", {u8"SMS智能威胁瞄具", NULL, 4, 0}},
        {"13120000030", {u8"5.56*45 30发聚合物弹匣", DA13120000030, 2, 4604}},
        {"13120000031", {u8"5.56*45 42发扩容弹匣", NULL, 3, 14880}},
        {"13120000032", {u8"SG552扩容弹匣", NULL, 4, 31500}},
        {"13120000033", {u8"5.56mm口径75发重型扩容弹匣", NULL, 4, 52500}},
        {"13120000034", {u8"5.56mm口径100发重型扩容弹匣", NULL, 4, 84000}},
        {"13120000035", {u8"Mini-14 20发弹匣", DA13120000035, 2, 5940}},
        {"13120000036", {u8"5.56*45 30发铝匣", DA13120000036, 2, 3209}},
        {"13120000037", {u8"5.56mm口径25发精确弹匣Lv2", NULL, 4, 15360}},
        {"13120000038", {u8"5.45mm口径30发快速弹匣Lv1", NULL, 3, 3528}},
        {"13120000040", {u8"5.45mm口径40发扩容弹匣", NULL, 3, 8468}},
        {"13120000041", {u8"5.45mm口径45发扩容弹匣", NULL, 3, 13911}},
        {"13120000042", {u8"5.45mm口径50发扩容弹匣", NULL, 4, 33760}},
        {"13120000044", {u8"5.45mm口径60发重型扩容弹匣", NULL, 3, 32490}},
        {"13120000045", {u8"5.45mm口径75发重型扩容弹匣", NULL, 4, 63300}},
        {"13120000046", {u8"5.45mm口径20发精确弹匣Lv1", NULL, 3, 4234}},
        {"13120000047", {u8"5.45mm口径25发精确弹匣Lv2", NULL, 4, 12384}},
        {"13120000048", {u8"7.62x39mm口径30发快速弹匣Lv1", NULL, 3, 3584}},
        {"13120000049", {u8"M14 30发弹匣", DA13120000049, 4, 26727}},
        {"13120000050", {u8"7.62x39mm口径34发扩容弹匣", NULL, 2, 3584}},
        {"13120000051", {u8"7.62x39mm口径38发扩容弹匣", NULL, 3, 8640}},
        {"13120000052", {u8"AKM刚制弹匣30发", NULL, 2, 10302}},
        {"13120000053", {u8"M14 50发弹鼓", DA13120000053, 3, 35467}},
        {"13120000054", {u8"G3 50发弹鼓", DA13120000054, 2, 16551}},
        {"13120000055", {u8"7.62x39mm口径75发重型扩容弹匣", NULL, 4, 52500}},
        {"13120000056", {u8"7.62x39mm口径20发精确弹匣Lv1", NULL, 2, 2580}},
        {"13120000057", {u8"7.62x39mm口径25发精确弹匣Lv2", NULL, 3, 9600}},
        {"13120000058", {u8"QSZ92G 20发快速弹匣Lv1", NULL, 2, 1351}},
        {"13120000060", {u8"QSZ92G 21发扩容弹匣", NULL, 2, 1802}},
        {"13120000061", {u8"QSZ92G 26发扩容弹匣", NULL, 3, 3686}},
        {"13120000064", {u8"QSZ92G 40发重型扩容弹匣", NULL, 3, 8016}},
        {"13120000068", {u8"ASh-12 24发扩容弹匣", NULL, 2, 5113}},
        {"13120000069", {u8"ASh-12 28发扩容弹匣", NULL, 3, 15079}},
        {"13120000070", {u8"ASh-12 32发扩容弹匣", NULL, 4, 33131}},
        {"13120000074", {u8"ASh-12 10发精确弹药弹匣", NULL, 2, 3266}},
        {"13120000075", {u8"ASh-12 12发精确弹药弹匣", NULL, 3, 13750}},
        {"13120000076", {u8"MP5 30发快速弹匣Lv1", NULL, 2, 1926}},
        {"13120000078", {u8"MP5 36发扩容弹匣", NULL, 2, 1926}},
        {"13120000079", {u8"MP5 42发扩容弹匣", NULL, 3, 5568}},
        {"13120000080", {u8"MP5 48发扩容弹匣", NULL, 3, 12135}},
        {"13120000082", {u8"MP5 60发重型扩容弹匣", NULL, 3, 24269}},
        {"13120000086", {u8"S12M 6发快速弹匣Lv1", NULL, 3, 6308}},
        {"13120000088", {u8"S12M 8发扩容弹匣", NULL, 2, 3225}},
        {"13120000089", {u8"S12M 10发扩容弹匣", NULL, 3, 8410}},
        {"13120000093", {u8"S12M 18发重型扩容弹匣", NULL, 4, 29400}},
        {"13120000100", {u8"PKM 125发重型扩容弹匣", NULL, 3, 21168}},
        {"13120000101", {u8"PKM 175发重型扩容弹匣", NULL, 3, 39424}},
        {"13120000104", {u8"SG50 6发扩容弹匣", NULL, 3, 17897}},
        {"13120000105", {u8"SG50 10发重型扩容弹匣", NULL, 4, 78040}},
        {"13120000107", {u8"SG50 15发精确弹匣Lv1", NULL, 2, 7604}},
        {"13120000108", {u8"SG50 20发精确弹匣Lv2", NULL, 3, 50003}},
        {"13120000111", {u8"SVM 6发扩容弹匣", NULL, 4, 16189}},
        {"13120000112", {u8"SVM 8发扩容弹匣", NULL, 5, 45233}},
        {"13120000114", {u8"SVM 4发精确弹匣Lv1", NULL, 3, 5733}},
        {"13120000115", {u8"SVM 5发精确弹匣Lv2", NULL, 5, 45233}},
        {"13120000122", {u8"沙漠之鹰 10发扩容弹匣", NULL, 3, 2784}},
        {"13120000123", {u8"沙漠之鹰 12发扩容弹匣", NULL, 3, 6826}},
        {"13120000124", {u8"沙漠之鹰 14发扩容弹匣", NULL, 5, 25704}},
        {"13120000125", {u8"沙漠之鹰 7发精确弹匣Lv1", NULL, 3, 6696}},
        {"13120000126", {u8"UZI 32发快速弹匣Lv1", NULL, 2, 2640}},
        {"13120000128", {u8"UZI 36发扩容弹匣", NULL, 2, 2640}},
        {"13120000129", {u8"UZI 42发扩容弹匣", NULL, 3, 5568}},
        {"13120000130", {u8"UZI 48发扩容弹匣", NULL, 3, 8352}},
        {"13120000131", {u8"UZI 60发重型扩容弹匣", NULL, 3, 12701}},
        {"13120000134", {u8"野牛 64发扩容弹匣", NULL, 1, 1290}},
        {"13120000135", {u8"野牛 81发重型扩容弹匣", NULL, 2, 5967}},
        {"13120000136", {u8"野牛 45发快速弹匣Lv1", NULL, 2, 4205}},
        {"13120000137", {u8"野牛 45发快速弹匣Lv2", NULL, 3, 8410}},
        {"13120000138", {u8"野牛 45发快速弹匣Lv3", NULL, 3, 14688}},
        {"13120000142", {u8"AMT45 25发快速弹匣Lv1", NULL, 2, 5204}},
        {"13120000144", {u8"AMT45 30发扩容弹匣", NULL, 3, 6939}},
        {"13120000145", {u8"AMT45 35发扩容弹匣", NULL, 3, 17382}},
        {"13120000148", {u8"AMT45 20发精确弹匣Lv1", NULL, 2, 5204}},
        {"13120000149", {u8"AMT45 25发精确弹匣Lv2", NULL, 3, 7243}},
        {"13120000150", {u8"SR25 20发弹匣", DA13120000150, 4, 19218}},
        {"13120000151", {u8"R93 6发快速弹匣A等", NULL, 3, 6889}},
        {"13120000152", {u8"R93 8发扩容弹匣", NULL, 3, 6444}},
        {"13120000153", {u8"R93 10发扩容弹匣", NULL, 3, 6889}},
        {"13120000154", {u8"R93 5发精确弹匣", NULL, 3, 6444}},
        {"13120000155", {u8"R93 6发精确弹匣A等", NULL, 3, 6889}},
        {"13120000157", {u8"AK胶布双弹匣", NULL, 3, 6684}},
        {"13120000159", {u8"VSS 10发快速弹匣Lv1", NULL, 3, 5204}},
        {"13120000164", {u8"VSS 25发扩容弹匣", NULL, 3, 7243}},
        {"13120000165", {u8"VSS 30发扩容弹匣", NULL, 4, 20664}},
        {"13120000166", {u8"VSS 10发精确弹匣Lv1", NULL, 3, 5204}},
        {"13120000167", {u8"VSS 15发精确弹匣Lv2", NULL, 3, 6939}},
        {"13120000168", {u8"7.62x51mm口径24发扩容弹匣", NULL, 3, 5568}},
        {"13120000169", {u8"7.62x51mm口径28发扩容弹匣", NULL, 3, 15927}},
        {"13120000170", {u8"7.62x51mm口径32发扩容弹匣", NULL, 4, 32928}},
        {"13120000171", {u8"7.62x51mm口径50发重型扩容弹匣", NULL, 4, 64680}},
        {"13120000172", {u8"7.62x51mm口径快速弹匣Lv1", NULL, 2, 2640}},
        {"13120000173", {u8"G3 30发弹匣", DA13120000173, 3, 12335}},
        {"13120000174", {u8"SCARH 50发弹鼓", DA13120000174, 3, 25546}},
        {"13120000175", {u8"7.62x51mm口径8发狙击扩容弹匣", NULL, 4, 13675}},
        {"13120000176", {u8"7.62x51mm口径10发狙击扩容弹匣", NULL, 5, 54245}},
        {"13120000177", {u8"7.62x51mm口径狙击快速弹匣Lv1", NULL, 4, 13854}},
        {"13120000178", {u8"7.62x51mm口径6发狙击精确弹匣Lv1", NULL, 3, 3757}},
        {"13120000179", {u8"SVD 15发扩容弹匣", NULL, 3, 7056}},
        {"13120000180", {u8"SVD 20发扩容弹匣", NULL, 3, 15600}},
        {"13120000181", {u8"SVD 5发快速弹匣Lv1", NULL, 2, 3330}},
        {"13120000182", {u8"SVD 6发精确弹匣Lv1", NULL, 3, 8640}},
        {"13120000183", {u8"P90 50发快速弹匣Lv1", NULL, 2, 4060}},
        {"13120000184", {u8"P90 50发快速弹匣Lv3", NULL, 3, 8468}},
        {"13120000185", {u8"M249 150发重型扩容弹匣", NULL, 3, 35465}},
        {"13120000186", {u8"M249 200发重型扩容弹匣", NULL, 4, 65812}},
        {"13120000187", {u8".357口径左轮6发快速弹匣Lv1", NULL, 2, 1730}},
        {"13120000188", {u8".357口径左轮6发精确弹匣Lv1", NULL, 3, 5629}},
        {"13120000189", {u8".357口径左轮6发精确弹匣Lv2", NULL, 3, 10020}},
        {"13120000190", {u8"G18 21发扩容弹匣", NULL, 3, 2784}},
        {"13120000191", {u8"G18 25发扩容弹匣", NULL, 3, 4116}},
        {"13120000192", {u8"G18 32发扩容弹匣", NULL, 3, 5763}},
        {"13120000193", {u8"G18 40发重型扩容弹匣", NULL, 3, 10618}},
        {"13120000194", {u8"G18 50发重型扩容弹匣", NULL, 3, 17696}},
        {"13120000195", {u8"QBZ95-1 36发扩容弹匣", NULL, 2, 1760}},
        {"13120000196", {u8"QBZ95-1 42发扩容弹匣", NULL, 2, 3108}},
        {"13120000197", {u8"QBZ95-1 70发重型扩容弹匣", NULL, 2, 6750}},
        {"13120000198", {u8"QBZ95-1 90发重型扩容弹匣", NULL, 3, 10800}},
        {"13120000199", {u8"QBZ95-1 35发快速弹匣Lv1", NULL, 2, 1760}},
        {"13120000200", {u8"QBZ95-1 20发精确弹匣Lv1", NULL, 2, 2640}},
        {"13120000201", {u8"QBZ95-1 25发精确弹匣Lv2", NULL, 2, 3108}},
        {"13120000202", {u8"Vector 32发扩容弹匣", NULL, 3, 5880}},
        {"13120000203", {u8"Vector 40发扩容弹匣", NULL, 3, 15456}},
        {"13120000204", {u8"Vector 50发扩容弹匣", NULL, 4, 42200}},
        {"13120000205", {u8"Vector 24发快速弹匣Lv1", NULL, 3, 5880}},
        {"13120000216", {u8"M700快速弹匣", NULL, 3, 4640}},
        {"13120000217", {u8"M700扩容弹匣", NULL, 3, 4640}},
        {"13120000218", {u8"M700扩容弹匣2级", NULL, 4, 15936}},
        {"13120000219", {u8"M700重型扩容弹匣", NULL, 5, 48640}},
        {"13120000220", {u8"AWM快速弹匣", NULL, 3, 7584}},
        {"13120000221", {u8"AWM扩容弹匣", NULL, 4, 13280}},
        {"13120000222", {u8"AWM扩容弹匣2级", NULL, 5, 40260}},
        {"13120000223", {u8"AWM重型扩容弹匣", NULL, 5, 85250}},
        {"13120000224", {u8"93R快速弹匣", NULL, 2, 1856}},
        {"13120000225", {u8"93R扩容弹匣", NULL, 2, 1856}},
        {"13120000226", {u8"93R扩容弹匣2级", NULL, 3, 2823}},
        {"13120000227", {u8"93R重型扩容弹匣", NULL, 3, 3764}},
        {"13120000231", {u8"SR25弹匣", NULL, 3, 4322}},
        {"13120000234", {u8"M4扩容45发弹匣", DA13120000234, 3, 19196}},
        {"13120000235", {u8"M4弹鼓60发", DA13120000235, 3, 25530}},
        {"13120000236", {u8"M4超大容量弹鼓", NULL, 1, 0}},
        {"13120000239", {u8"AKM延长匣40发", DA13120000239, 3, 19157}},
        {"13120000240", {u8"AK762弹匣30发（木色）", DA13120000240, 2, 6606}},
        {"13120000241", {u8"AKM大弹鼓70发", DA13120000241, 3, 25576}},
        {"13120000243", {u8"AK545口径30发弹匣", DA13120000243, 2, 3202}},
        {"13120000245", {u8"AKS-74U延长弹匣45发", DA13120000245, 3, 19153}},
        {"13120000246", {u8"AK12聚合物30发弹匣", DA13120000246, 2, 3229}},
        {"13120000247", {u8"AKS-74U聚合物弹鼓75发", DA13120000247, 3, 25616}},
        {"13120000249", {u8"M14 20发弹匣", DA13120000249, 3, 20329}},
        {"13120000250", {u8"SCARH 30发弹匣", DA13120000250, 3, 26642}},
        {"13120000251", {u8"762x51口径50发弹鼓", NULL, 5, 52500}},
        {"13120000253", {u8"VSS30发弹匣", DA13120000253, 3, 13624}},
        {"13120000254", {u8"VSS 45发弹匣", DA13120000254, 4, 35511}},
        {"13120000256", {u8"AUG60发弹鼓", DA13120000256, 3, 25534}},
        {"13120000258", {u8"5.8新式60发弹鼓", DA13120000258, 2, 16499}},
        {"13120000260", {u8"ASh-12扩容30发弹匣", DA13120000260, 4, 35698}},
        {"13120000262", {u8"M7 30发6.8弹匣", DA13120000262, 3, 20401}},
        {"13120000263", {u8"M7 45发6.8弹鼓", DA13120000263, 4, 35599}},
        {"13120000267", {u8"Mini-14 30发弹匣", DA13120000267, 3, 14913}},
        {"13120000271", {u8"Vector扩容30发弹匣", DA13120000271, 3, 14272}},
        {"13120000272", {u8"Vector扩容40发弹匣", DA13120000272, 4, 26759}},
        {"13120000273", {u8"Vector扩容CMAG70发", DA13120000273, 3, 35523}},
        {"13120000277", {u8"MP5 50发弹鼓", DA13120000277, 4, 35463}},
        {"13120000279", {u8"UZI 35发弹匣", DA13120000279, 2, 4590}},
        {"13120000280", {u8"UZI 45发弹匣", DA13120000280, 2, 6035}},
        {"13120000282", {u8"野牛 64发弹筒", DA13120000282, 2, 6023}},
        {"13120000284", {u8"AWM 7发弹匣", NULL, 5, 59063}},
        {"13120000286", {u8"M700 10发弹匣", DA13120000286, 3, 25687}},
        {"13120000289", {u8"S12K扩容10发弹匣", DA13120000289, 2, 5565}},
        {"13120000290", {u8"S12K扩容15发弹匣", NULL, 1, 0}},
        {"13120000291", {u8"S12K扩容24发弹鼓", DA13120000291, 3, 13851}},
        {"13120000293", {u8"G系手枪25发弹匣", DA13120000293, 2, 4170}},
        {"13120000294", {u8"G系手枪33发弹匣", DA13120000294, 2, 5442}},
        {"13120000296", {u8"沙鹰13发弹匣", DA13120000296, 2, 4944}},
        {"13120000298", {u8"93R 18发弹匣", DA13120000298, 2, 3386}},
        {"13120000299", {u8"93R 24发弹匣", DA13120000299, 2, 4442}},
        {"13120000300", {u8"SVD 20发弹匣", DA13120000300, 3, 17322}},
        {"13120000301", {u8"PKM扩容弹箱", DA13120000301, 3, 25564}},
        {"13120000304", {u8"P90 50发弹匣", NULL, 4, 30190}},
        {"13120000306", {u8"勇士30发弹匣", NULL, 3, 3561}},
        {"13120000307", {u8"勇士45发扩容弹匣", DA13120000307, 4, 16578}},
        {"13120000308", {u8"兵种发射器弹药", DA13120000308, 6, 255421}},
        {"13120000313", {u8"AKM30发聚合物弹匣", DA13120000313, 2, 3215}},
        {"13120000314", {u8"R93 15发弹匣", DA13120000314, 4, 25616}},
        {"13120000315", {u8"SG552 30发弹匣", DA13120000315, 2, 3287}},
        {"13120000317", {u8"SG552 45发扩容弹匣", DA13120000317, 3, 16500}},
        {"13120000318", {u8"SMG45 40发扩容弹匣", DA13120000318, 3, 16500}},
        {"13120000319", {u8"MP7 30发弹匣", DA13120000319, 4, 14272}},
        {"13120000320", {u8"MP7 40发弹匣", DA13120000320, 4, 26795}},
        {"13120000321", {u8"MP7 60发弹鼓", DA13120000321, 4, 35523}},
        {"13120000323", {u8"K33 30发弹匣", DA13120000323, 1, 0}},
        {"13120000324", {u8"K33 40发扩容弹匣", DA13120000324, 1, 0}},
        {"13120000327", {u8"AKS74U 30发弹匣", DA13120000327, 2, 3202}},
        {"13120000329", {u8"5.8新式30发弹匣", DA13120000329, 2, 6606}},
        {"13120000330", {u8"PSG 20发扩容弹匣", DA13120000330, 3, 17322}},
        {"13120000331", {u8"SR25 30发扩容弹匣", DA13120000331, 4, 35457}},
        {"13120000332", {u8"M250 75发弹链", DA13120000332, 2, 35507}},
        {"13120000333", {u8"AR 60发扩容弹匣", DA13120000333, 4, 35474}},
        {"13120000334", {u8"M1911 11发扩容弹匣", DA13120000334, 2, 3762}},
        {"13120000340", {u8"霰弹枪快速装填器", DA13120000340, 2, 6573}},
        {"13120000341", {u8"新式45发扩容弹匣", DA13120000341, 4, 19124}},
        {"13120000342", {u8"AR聚合物30发 弹匣", DA13120000342, 2, 4569}},
        {"13120000343", {u8"5.8新式45发 扩容弹匣", DA13120000343, 3, 16407}},
        {"13120000344", {u8"新式75发扩容弹鼓", DA13120000344, 4, 25459}},
        {"13120000345", {u8"45发 K437扩容弹匣", DA13120000345, 4, 35399}},
        {"13120000348", {u8"K437 60发弹鼓", DA13120000348, 4, 35474}},
        {"13120000359", {u8"MK4730发弹匣", DA13120000359, 3, 35474}},
        {"13120000361", {u8"MK4 48发弹匣", DA13120000361, 4, 15316}},
        {"13120000363", {u8"FS-12短弹匣", DA13120000363, 3, 9190}},
        {"13120000364", {u8"FS-12加长弹匣", DA13120000364, 3, 12061}},
        {"13120000365", {u8"FS-12扩容弹鼓", DA13120000365, 3, 16082}},
        {"13120000371", {u8"M82扩容弹鼓", DA13120000371, 3, 35474}},
        {"13120000372", {u8"AUG45发扩容弹匣", DA13120000372, 3, 25526}},
        {"13120000378", {u8"SVCH扩容弹匣", DA13120000378, 3, 26606}},
        {"13120000379", {u8"SVCH凌风并联弹匣", DA13120000379, 4, 35474}},
        {"13120000380", {u8"HVK风怒供弹套件", DA13120000380, 4, 38343}},
        {"13120000381", {u8"HVK速射箭匣", DA13120000381, 4, 25526}},
        {"13120000389", {u8"汤姆逊加长弹匣", DA13120000389, 3, 30351}},
        {"13120000392", {u8"MDR.308扩容弹匣", DA13120000392, 4, 35599}},
        {"13120000394", {u8"M3通用机枪硬质弹箱", DA13120000394, 3, 0}},
        {"13120000395", {u8"M3通用机枪平衡弹箱", DA13120000395, 4, 0}},
        {"13120000400", {u8"HVK磐石供弹弹舱", NULL, 4, 53261}},
        {"13130000101", {u8"消焰器Lv1", NULL, 2, 2669}},
        {"13130000102", {u8"制退器Lv1", NULL, 2, 2669}},
        {"13130000103", {u8"制退器Lv2", NULL, 4, 11520}},
        {"13130000104", {u8"补偿器Lv1", NULL, 2, 2669}},
        {"13130000105", {u8"补偿器Lv2", NULL, 4, 11520}},
        {"13130000106", {u8"消音器Lv1", NULL, 2, 2568}},
        {"13130000107", {u8"消音器Lv2", NULL, 3, 8352}},
        {"13130000108", {u8"消音器Lv3", NULL, 5, 57888}},
        {"13130000109", {u8"重型消音器Lv1", NULL, 2, 2568}},
        {"13130000110", {u8"重型消音器Lv2", NULL, 3, 8352}},
        {"13130000111", {u8"大口径消焰器Lv1", NULL, 3, 4576}},
        {"13130000112", {u8"大口径制退器Lv1", NULL, 3, 4576}},
        {"13130000113", {u8"大口径制退器Lv2", NULL, 4, 24360}},
        {"13130000114", {u8"大口径制退器Lv3", NULL, 5, 79920}},
        {"13130000115", {u8"大口径补偿器Lv1", NULL, 3, 4576}},
        {"13130000116", {u8"大口径补偿器Lv2", NULL, 4, 24360}},
        {"13130000117", {u8"大口径补偿器Lv3", NULL, 5, 79920}},
        {"13130000118", {u8"大口径消音器Lv1", NULL, 2, 4576}},
        {"13130000119", {u8"大口径消音器Lv2", NULL, 3, 13272}},
        {"13130000120", {u8"大口径重型消音器Lv1", NULL, 2, 4576}},
        {"13130000121", {u8"大口径重型消音器Lv2", NULL, 3, 13272}},
        {"13130000122", {u8"霰弹消焰器Lv1", NULL, 3, 2688}},
        {"13130000123", {u8"霰弹制退器Lv1", NULL, 3, 2688}},
        {"13130000124", {u8"霰弹制退器Lv2", NULL, 4, 11520}},
        {"13130000125", {u8"霰弹补偿器Lv1", NULL, 3, 2688}},
        {"13130000126", {u8"霰弹补偿器Lv2", NULL, 4, 11520}},
        {"13130000127", {u8"霰弹消音器Lv1", NULL, 2, 2580}},
        {"13130000128", {u8"霰弹消音器Lv2", NULL, 3, 8352}},
        {"13130000129", {u8"霰弹重型消音器Lv1", NULL, 2, 2580}},
        {"13130000130", {u8"霰弹重型消音器Lv2", NULL, 3, 8352}},
        {"13130000131", {u8"霰弹喉缩Lv1", NULL, 3, 2688}},
        {"13130000132", {u8"霰弹喉缩Lv2", NULL, 4, 11520}},
        {"13130000133", {u8"AK机枪延长管枪口T3", NULL, 4, 38400}},
        {"13130000134", {u8"AK狙击延长管枪口T3", NULL, 4, 38400}},
        {"13130000135", {u8"Vector重型消音器枪口Mk3", NULL, 4, 74240}},
        {"13130000136", {u8"12.7口径重型消音器枪口T3", NULL, 4, 36439}},
        {"13130000137", {u8"M1014重型消音器枪口Rate-3", NULL, 2, 7580}},
        {"13130000138", {u8"S12M喉缩枪口Rate-3", NULL, 5, 55680}},
        {"13130000139", {u8"Russian9mm消音器", NULL, 2, 1160}},
        {"13130000140", {u8"MP5 SD一体式消音器", NULL, 3, 14560}},
        {"13130000141", {u8"AK DMR延长管", NULL, 4, 22288}},
        {"13130000142", {u8"AK LMG延长管", NULL, 4, 20608}},
        {"13130000143", {u8"VKS消音器", NULL, 3, 13750}},
        {"13130000144", {u8"ASh-12消音器", NULL, 4, 13750}},
        {"13130000145", {u8"M14消焰器", NULL, 3, 6889}},
        {"13130000146", {u8"M7消音器", NULL, 3, 6889}},
        {"13130000147", {u8"M7内置消音器", NULL, 3, 6889}},
        {"13130000148", {u8"M7消焰器", DA13130000148, 3, 6889}},
        {"13130000149", {u8"M700枪口", NULL, 4, 21611}},
        {"13130000153", {u8"AWM枪口", NULL, 3, 5555}},
        {"13130000154", {u8"SR25消音器", NULL, 6, 960000}},
        {"13130000155", {u8"实用消焰器", DA13130000155, 2, 3205}},
        {"13130000156", {u8"四孔消焰器", NULL, 4, 13000}},
        {"13130000157", {u8"实用消音器", DA13130000157, 3, 9454}},
        {"13130000158", {u8"钢制膛口制退器", DA13130000158, 3, 9404}},
        {"13130000159", {u8"炽火抑制器", DA13130000159, 4, 19153}},
        {"13130000160", {u8"钛金竞赛制退器", DA13130000160, 4, 35697}},
        {"13130000161", {u8"3级水平补偿器", NULL, 4, 23807}},
        {"13130000162", {u8"涡流消音器", NULL, 4, 24707}},
        {"13130000163", {u8"3级垂直补偿器", NULL, 4, 23807}},
        {"13130000164", {u8"轻语战术消音器", DA13130000164, 4, 35698}},
        {"13130000165", {u8"海神消焰器", DA13130000165, 4, 32979}},
        {"13130000166", {u8"泰坦补偿器", DA13130000166, 4, 35579}},
        {"13130000167", {u8"堡垒水平补偿器", DA13130000167, 4, 33132}},
        {"13130000168", {u8"沙暴垂直补偿器", DA13130000168, 4, 33153}},
        {"13130000169", {u8"死寂消音器", DA13130000169, 4, 33079}},
        {"13130000170", {u8"4级hive消音器附加隔热罩", NULL, 4, 12655}},
        {"13130000171", {u8"蜂巢消音器", NULL, 5, 51822}},
        {"13130000172", {u8"冲锋枪回声消音器", DA13130000172, 4, 35486}},
        {"13130000173", {u8"PBS俄式消音器", DA13130000173, 4, 19247}},
        {"13130000174", {u8"喇叭口消焰器", DA13130000174, 2, 4845}},
        {"13130000175", {u8"AK实用补偿器", DA13130000175, 3, 9456}},
        {"13130000176", {u8"AK勇火消音器", DA13130000176, 4, 23623}},
        {"13130000177", {u8"俄系冲锋枪精密消音器", DA13130000177, 4, 19201}},
        {"13130000178", {u8"鸟笼消焰器", DA13130000178, 2, 4807}},
        {"13130000179", {u8"4级重型556消音器", NULL, 5, 40000}},
        {"13130000180", {u8"漩涡消焰器", DA13130000180, 4, 19169}},
        {"13130000181", {u8"共鸣狙击枪消音器", DA13130000181, 4, 35760}},
        {"13130000182", {u8"余烬消音器", DA13130000182, 4, 35611}},
        {"13130000183", {u8"泰坦消音器", DA13130000183, 4, 35644}},
        {"13130000184", {u8"实用霰弹收束器", DA13130000184, 2, 1281}},
        {"13130000185", {u8"钢制霰弹枪制退器", NULL, 4, 23843}},
        {"13130000186", {u8"霰弹枪精密消音器", DA13130000186, 4, 13265}},
        {"13130000187", {u8"霰弹枪囚笼补偿器", DA13130000187, 4, 13263}},
        {"13130000188", {u8"霰弹枪巨炮制退器", DA13130000188, 4, 27815}},
        {"13130000189", {u8"霰弹枪涡流收束器", DA13130000189, 4, 27866}},
        {"13130000190", {u8"霰弹枪回声消音器", DA13130000190, 4, 20697}},
        {"13130000192", {u8"实用手枪消焰器", DA13130000192, 2, 3587}},
        {"13130000193", {u8"精英手枪制退器", DA13130000193, 2, 5757}},
        {"13130000194", {u8"精英手枪消焰器", NULL, 3, 5579}},
        {"13130000195", {u8"净化手枪消音器", DA13130000195, 2, 5746}},
        {"13130000196", {u8"M7实用消音器", DA13130000196, 4, 19208}},
        {"13130000197", {u8"M7精英菱形消音", NULL, 4, 45483}},
        {"13130000198", {u8"P90钢火消音器", DA13130000198, 4, 25634}},
        {"13130000199", {u8"黑帮消音器", NULL, 3, 18869}},
        {"13130000201", {u8"OPS消音器", DA13130000201, 3, 8031}},
        {"13130000202", {u8"DTK制退器", DA13130000202, 4, 25597}},
        {"13130000204", {u8"烛火消焰器", DA13130000204, 4, 35457}},
        {"13130000208", {u8"先进多口径消音器", DA13130000208, 4, 35486}},
        {"13130000209", {u8"薪火螺旋消焰器", DA13130000209, 4, 24734}},
        {"13130000210", {u8"军规消焰器", DA13130000210, 4, 35457}},
        {"13130000211", {u8"SR-3M隐击消音器", DA13130000211, 4, 25625}},
        {"13130000214", {u8"通用消焰器（可选）", DA13130000214, 3, 0}},
        {"13130000215", {u8"通用消音器（可选）", DA13130000215, 3, 0}},
        {"13130000216", {u8"725双管霰弹枪牛仔消音器", DA13130000216, 4, 31046}},
        {"13130000217", {u8"亚音速消音器", DA13130000217, 4, 0}},
        {"13130000224", {u8"FFC双流制退器", DA13130000224, 4, 44086}},
        {"13130000227", {u8"杠杆式步枪守望者钢制制退器", DA13130000227, 4, 20434}},
        {"13130000229", {u8"蛛网钛制制退器", DA13130000229, 4, 22207}},
        {"13130000235", {u8"RM277断流消音器", DA13130000235, 4, 25379}},
        {"13140000001", {u8"三角握把3级", NULL, 5, 33750}},
        {"13140000002", {u8"垂直握把1级", NULL, 2, 2060}},
        {"13140000003", {u8"镂空握把1级", NULL, 2, 2060}},
        {"13140000004", {u8"三角握把2级改款", NULL, 3, 6761}},
        {"13140000006", {u8"特型握把3级", NULL, 3, 17550}},
        {"13140000007", {u8"阻手器1级改款", NULL, 2, 2060}},
        {"13140000008", {u8"阻手器2级", NULL, 3, 6761}},
        {"13140000010", {u8"镂空握把2级", NULL, 3, 6761}},
        {"13140000011", {u8"垂直握把2级改款", NULL, 3, 6761}},
        {"13140000012", {u8"斜侧握把3级", NULL, 5, 33750}},
        {"13140000013", {u8"三角握把2级", NULL, 3, 6761}},
        {"13140000014", {u8"镂空握把3级", NULL, 5, 33750}},
        {"13140000015", {u8"三角握把1级", NULL, 2, 2060}},
        {"13140000016", {u8"垂直握把2级风格款", NULL, 3, 6761}},
        {"13140000017", {u8"垂直握把2级", NULL, 3, 6761}},
        {"13140000018", {u8"垂直握把3级", NULL, 5, 33750}},
        {"13140000019", {u8"阻手器1级", NULL, 2, 2060}},
        {"13140000020", {u8"阻手器3级", NULL, 5, 33750}},
        {"13140000021", {u8"实用垂直握把", DA13140000021, 2, 3224}},
        {"13140000022", {u8"相位战斗前握把", DA13140000022, 4, 35646}},
        {"13140000023", {u8"迷你阻手器", DA13140000023, 2, 3227}},
        {"13140000024", {u8"竞赛阻手器", DA13140000024, 4, 19287}},
        {"13140000025", {u8"VFG骑士前握把", DA13140000025, 3, 9432}},
        {"13140000026", {u8"斜角阻手器", DA13140000026, 4, 19138}},
        {"13140000027", {u8"战术三角握把", DA13140000027, 4, 19241}},
        {"13140000028", {u8"ZFSG战术握把", DA13140000028, 2, 3224}},
        {"13140000029", {u8"RK-0前握把", DA13140000029, 4, 19137}},
        {"13140000030", {u8"密令斜角握把", DA13140000030, 4, 35771}},
        {"13140000031", {u8"脚架握把", NULL, 4, 21894}},
        {"13140000032", {u8"战术垂直握把", DA13140000032, 4, 19161}},
        {"13140000033", {u8"幻影垂直握把", DA13140000033, 4, 35503}},
        {"13140000034", {u8"共振人体工程握把", DA13140000034, 4, 35709}},
        {"13140000035", {u8"X25U斜侧战斗握把", DA13140000035, 4, 19294}},
        {"13140000036", {u8"K1精英斜角握把", DA13140000036, 4, 19237}},
        {"13140000037", {u8"折叠握把", DA13140000037, 3, 9391}},
        {"13140000038", {u8"伸缩脚架握把", DA13140000038, 4, 19260}},
        {"13140000039", {u8"共振二代前握把", DA13140000039, 4, 35789}},
        {"13140000040", {u8"CR棱镜阻手器", DA13140000040, 4, 19305}},
        {"13140000041", {u8"破晓垂直手电握把", DA13140000041, 4, 19158}},
        {"13140000042", {u8"黎明三角手电握把", DA13140000042, 4, 35578}},
        {"13140000043", {u8"EC通用前阻手", DA13140000043, 4, 35459}},
        {"13140000044", {u8"共振三代握把", DA13140000044, 4, 35459}},
        {"13150000001", {u8"M203下挂榴弹发射器", NULL, 1, 0}},
        {"13150000002", {u8"OLIGHT Baldr Pro R多功能手电", NULL, 1, 0}},
        {"13160000001", {u8"激光手电1级", NULL, 2, 2060}},
        {"13160000002", {u8"激光手电2级", NULL, 3, 6761}},
        {"13160000003", {u8"手电1级", NULL, 2, 2060}},
        {"13160000004", {u8"激光1级", NULL, 2, 2060}},
        {"13160000005", {u8"PEQ-2红色激光镭指", DA13160000005, 4, 19141}},
        {"13160000006", {u8"LA-3C绿色激光镭指", DA13160000006, 4, 19290}},
        {"13160000007", {u8"耀斑战术手电", DA13160000007, 4, 41667}},
        {"13160000008", {u8"实用枪灯", DA13160000008, 3, 8730}},
        {"13160000009", {u8"PERST-7蓝色激光镭指", DA13160000009, 4, 19212}},
        {"13160000010", {u8"DBAL-X2紫色激光镭指", DA13160000010, 4, 19160}},
        {"13160000011", {u8"PEQ-2激光指示器", NULL, 1, 0}},
        {"13160000012", {u8"DBAL-X2激光指示器", NULL, 1, 0}},
        {"13160000013", {u8"CAR15绑手电", DA13160000013, 2, 2294}},
        {"13160000014", {u8"OLIGHT Baldr Pro R多功能手电", DA13160000014, 4, 25521}},
        {"13160000015", {u8"下挂手枪灯", DA13160000015, 3, 9389}},
        {"13160000016", {u8"OLIGHT Odin S战术手电", DA13160000016, 4, 41667}},
        {"13160000017", {u8"德穆兰激光", DA13160000017, 4, 0}},
        {"13160000018", {u8"OLIGHT WARRIOR 3S战术手电", DA13160000018, 4, 47619}},
        {"13160000020", {u8"JAD下挂激光", DA13160000020, 4, 19160}},
        {"13170000001", {u8"AWM两脚架", DA13170000001, 3, 20324}},
        {"13170000002", {u8"PKM两脚架", DA13170000002, 3, 8534}},
        {"13170000003", {u8"SV98两脚架", DA13170000003, 2, 4893}},
        {"13170000004", {u8"实用两脚架", DA13170000004, 3, 13857}},
        {"13170000005", {u8"AUG脚架", DA13170000005, 3, 9073}},
        {"13170000006", {u8"QBZ95-1枪管脚架", NULL, 3, 3561}},
        {"13170000007", {u8"AKM枪管脚架", NULL, 3, 3561}},
        {"13170000008", {u8"AK12脚架", DA13170000008, 3, 8792}},
        {"13170000011", {u8"QJB201脚架", DA13170000011, 4, 20324}},
        {"13170000013", {u8"巨像稳定器", DA13170000013, 4, 42602}},
        {"13200000002", {u8"斥候转换套件", NULL, 4, 34134}},
        {"13200000003", {u8"Vector客制化导轨护木", NULL, 3, 15240}},
        {"13200000005", {u8"AK无托套件", NULL, 3, 8888}},
        {"13200000006", {u8"AWM穹顶套件", DA13200000006, 4, 20292}},
        {"13200000007", {u8"勇士弹匣井", NULL, 1, 0}},
        {"13200000008", {u8"X85战斗测距仪", DA13200000008, 5, 76211}},
        {"13210000012", {u8"微型瞄具增高架", DA13210000012, 3, 6435}},
        {"13210000013", {u8"多用途战术增高架", DA13210000013, 3, 6435}},
        {"13210000014", {u8"MEO微型瞄具增高架", DA13210000014, 3, 7354}},
        {"13220000001", {u8"95长弓平台套件", DA13220000001, 4, 16432}},
        {"13240000002", {u8"P90枪托垫", DA13240000002, 4, 38615}},
        {"13240000005", {u8"AUG枪托垫", DA13240000005, 3, 25739}},
        {"13240000006", {u8"AK枪托缓冲垫", DA13240000006, 2, 2069}},
        {"13240000009", {u8"RM277托垫", DA13240000009, 4, 12870}},
        {"13240000017", {u8"MDR.308缓冲托垫", DA13240000017, 4, 26828}},
        {"13250000005", {u8"PSG-1精确扳机", DA13250000005, 4, 23104}},
        {"13250000006", {u8"M1911夜鹰战术扳机", DA13250000006, 3, 6614}},
        {"13250000008", {u8"725双动扳机", DA13250000008, 4, 0}},
        {"13250000009", {u8"725双发扳机", DA13250000009, 4, 0}},
        {"13260000003", {u8"通用后握贴片", NULL, 4, 13000}},
        {"13270000001", {u8"燃烧罐", DA13270000001, 4, 14448}},
        {"13270000002", {u8"液氮罐", DA13270000002, 4, 14000}},
        {"13270000003", {u8"维修装置虚拟配件", DA13270000003, 4, 14000}},
        {"13280000001", {u8"连接器", DA13280000001, 3, 5714}},
        {"13290000001", {u8"通用托腮板", DA13290000001, 3, 9455}},
        {"13290000002", {u8"M700托腮板", DA13290000002, 4, 14590}},
        {"13290000003", {u8"QBZ托腮板", DA13290000003, 3, 18557}},
        {"13290000006", {u8"RM277托腮板", DA13290000006, 4, 12804}},
        {"13290000014", {u8"MDR.308托腮板", DA13290000014, 4, 26691}},
        {"13320000001", {u8"游侠护木片", DA13320000001, 2, 5119}},
        {"13320000002", {u8"IWRC风格护木片", NULL, 3, 3561}},
        {"13320000003", {u8"KAC护木片1", DA13320000003, 1, 0}},
        {"13320000004", {u8"KAC护木片2", DA13320000004, 1, 0}},
        {"13320000005", {u8"KC猎犬护木片", DA13320000005, 2, 5119}},
        {"13320000006", {u8"KAC护木片4", DA13320000006, 1, 0}},
        {"13320000007", {u8"KAC护木片5", DA13320000007, 1, 0}},
        {"13320000008", {u8"DD护木片1", DA13320000008, 1, 0}},
        {"13320000009", {u8"DD护木片2", DA13320000009, 1, 0}},
        {"13320000010", {u8"DD蟒蛇护木片", DA13320000010, 2, 5119}},
        {"13320000011", {u8"DD护木片4", DA13320000011, 1, 0}},
        {"13320000012", {u8"DD护木片5", DA13320000012, 1, 0}},
        {"13320000013", {u8"蜂网护木片1", DA13320000013, 1, 0}},
        {"13320000014", {u8"蜂网护木片2", DA13320000014, 1, 0}},
        {"13320000015", {u8"狂蜂护木片", DA13320000015, 2, 5119}},
        {"13320000016", {u8"蜂网护木片4", DA13320000016, 1, 0}},
        {"13320000017", {u8"蜂网护木片5", DA13320000017, 1, 0}},
        {"13320000018", {u8"组合式护木片1", DA13320000018, 1, 0}},
        {"13320000019", {u8"组合式护木片2", DA13320000019, 1, 0}},
        {"13320000020", {u8"组合式护木片", DA13320000020, 2, 5142}},
        {"13320000021", {u8"组合式护木片4", DA13320000021, 1, 0}},
        {"13320000022", {u8"组合式护木片5", DA13320000022, 1, 0}},
        {"13320000023", {u8"游侠护木片1", DA13320000023, 4, 35457}},
        {"13320000024", {u8"游侠护木片2", DA13320000024, 4, 35457}},
        {"13320000025", {u8"游侠护木片4", DA13320000025, 4, 35457}},
        {"13320000026", {u8"游侠护木片5", DA13320000026, 4, 35457}},
        {"13330000001", {u8"稳固握把底座", DA13330000001, 4, 17769}},
        {"13330000002", {u8"平衡握把底座", DA13330000002, 4, 17765}},
        {"13340000001", {u8"蜜獾小口径快拔套(黑)", DA13340000001, 2, 5119}},
        {"13340000002", {u8"野蜂冲锋枪快拔套(黑)", DA13340000002, 2, 5119}},
        {"13340000003", {u8"郊狼中间威力口径快拔套(黑)", DA13340000003, 2, 5119}},
        {"13340000004", {u8"灰熊全威力口径快拔套(黑)", DA13340000004, 2, 5119}},
        {"13340000005", {u8"蜜獾小口径快拔套(绿)", DA13340000005, 2, 5119}},
        {"13340000006", {u8"野蜂冲锋枪快拔套(绿)", DA13340000006, 2, 5119}},
        {"13340000007", {u8"郊狼中间威力快拔套(绿)", DA13340000007, 2, 5119}},
        {"13340000008", {u8"灰熊全威力快拔套(绿)", DA13340000008, 2, 5119}},
        {"13340000009", {u8"蜜獾小口径快拔套(沙)", DA13340000009, 2, 5119}},
        {"13340000010", {u8"野蜂冲锋枪快拔套(沙)", DA13340000010, 2, 5119}},
        {"13340000011", {u8"郊狼中间威力快拔套(沙)", DA13340000011, 2, 5119}},
        {"13340000012", {u8"灰熊全威力快拔套(沙)", DA13340000012, 2, 5119}},
        {"13350000001", {u8"实用侧机瞄", DA13350000001, 2, 3539}},
        {"13370000001", {u8"蜂网遮光罩", DA13370000001, 4, 14227}},
        {"13380000002", {u8"M1911夜鹰战术击锤", DA13380000002, 3, 6614}},
        {"13390000002", {u8"新式腾龙高速导气箍", DA13390000002, 4, 38506}},
        {"13390000003", {u8"新式腾龙稳固导气箍", DA13390000003, 4, 19253}},
        {"13390000006", {u8"QJB201新式高速导气箍", DA13390000006, 3, 19253}},
        {"13390000007", {u8"QJB201新式稳固导气箍", DA13390000007, 3, 6418}},
        {"13390000008", {u8"K437增程导气", NULL, 4, 0}},
        {"13400000002", {u8"AKS74U导轨上护木", DA13400000002, 3, 8048}},
        {"13410000001", {u8"R93枪管隔热网", DA13410000001, 2, 5116}},
        {"13410000002", {u8"SUR隔热外罩", DA13410000002, 4, 25546}},
        {"13420000002", {u8"QCQ171新式高射速化枪机", DA13420000002, 3, 19253}},
        {"13420000003", {u8"QCQ171新式稳固枪机", DA13420000003, 3, 19253}},
        {"13420000005", {u8"SVCH镀铬爆发枪机", DA13420000005, 4, 26756}},
        {"13430000001", {u8"泽宁特拉机柄帽", DA13430000001, 2, 1606}},
        {"13440000002", {u8"复合弓轻型弓臂", DA13440000002, 4, 25671}},
        {"13440000003", {u8"复合弓重型弓臂", DA13440000003, 4, 25671}},
        {"13450000002", {u8"复合弓均衡握把片", DA13450000002, 4, 15402}},
        {"13450000003", {u8"复合弓增强握把片", DA13450000003, 4, 15356}},
        {"13460030001", {u8"挂饰-激素枪", DA13460030001, 4, 0}},
        {"13460030002", {u8"挂饰-复合弓", DA13460030002, 4, 0}},
        {"13460030003", {u8"挂饰-三联装手炮", DA13460030003, 4, 0}},
        {"13460030004", {u8"挂饰-无人机", DA13460030004, 4, 0}},
        {"13460030005", {u8"挂饰-信号破译器", DA13460030005, 4, 0}},
        {"13460030006", {u8"挂饰-磁吸炸弹", DA13460030006, 4, 0}},
        {"13460030007", {u8"挂饰-书本", DA13460030007, 4, 0}},
        {"13460030008", {u8"挂饰-摩托车头盔", DA13460030008, 4, 0}},
        {"13460030009", {u8"挂饰-纸牌", DA13460030009, 4, 0}},
        {"13460030010", {u8"挂饰-白玫瑰", DA13460030010, 4, 0}},
        {"13460030011", {u8"挂饰-巡飞弹发射器", DA13460030011, 4, 0}},
        {"13460030012", {u8"挂饰-尖峰行动", DA13460030012, 4, 0}},
        {"13460030013", {u8"挂饰-曼德尔砖", DA13460030013, 4, 0}},
        {"13460030014", {u8"挂饰-牧羊人行动", DA13460030014, 4, 0}},
        {"13460030015", {u8"挂饰-飓风行动", DA13460030015, 4, 0}},
        {"13460030016", {u8"挂饰-赤枭", DA13460030016, 5, 0}},
        {"13460030017", {u8"挂饰-突围行动", DA13460030017, 4, 0}},
        {"13460030018", {u8"挂饰-黑暗力量", DA13460030018, 5, 0}},
        {"13460030019", {u8"挂饰-零度协议", DA13460030019, 4, 0}},
        {"13460030020", {u8"挂饰-惊魂之夜", DA13460030020, 4, 0}},
        {"13460030021", {u8"挂饰-黄金坦克", DA13460030021, 5, 0}},
        {"13460030022", {u8"挂饰-坦克", DA13460030022, 4, 0}},
        {"13460030023", {u8"挂饰-猎鳄行动", DA13460030023, 4, 0}},
        {"13460030024", {u8"挂饰-白鹰军团", DA13460030024, 4, 0}},
        {"13460030025", {u8"挂饰-保持专注", DA13460030025, 4, 0}},
        {"13460030026", {u8"挂饰-蚀金玫瑰", DA13460030026, 5, 0}},
        {"13460030027", {u8"挂饰-全球攻势", DA13460030027, 4, 0}},
        {"13460030028", {u8"挂饰-枪匠", DA13460030028, 4, 250000}},
        {"13460030029", {u8"阿萨拉卫士", DA13460030029, 4, 0}},
        {"13460030030", {u8"挂饰-集群装置", DA13460030030, 4, 0}},
        {"13460030031", {u8"挂饰-地下交易", DA13460030031, 4, 0}},
        {"13460030032", {u8"挂饰-哈夫克工业", DA13460030032, 4, 0}},
        {"13460030033", {u8"挂饰-Relink", DA13460030033, 4, 0}},
        {"13460030034", {u8"挂饰-维京", DA13460030034, 4, 0}},
        {"13460030035", {u8"挂饰-R病毒", DA13460030035, 4, 0}},
        {"13460030036", {u8"挂饰-怜悯", DA13460030036, 5, 0}},
        {"13460030037", {u8"挂饰-动力风潮", DA13460030037, 4, 0}},
        {"13460030038", {u8"挂饰-水墨阴阳", DA13460030038, 5, 0}},
        {"13460030039", {u8"挂饰-先驱者", DA13460030039, 4, 0}},
        {"13460030040", {u8"挂饰-机动小队", DA13460030040, 4, 0}},
        {"13460030041", {u8"挂饰-战争之王", DA13460030041, 4, 0}},
        {"13460030042", {u8"挂饰-王牌座驾", DA13460030042, 4, 0}},
        {"13460030043", {u8"挂饰-创益工坊", DA13460030043, 4, 0}},
        {"13460030044", {u8"挂饰-特勤物资", DA13460030044, 4, 0}},
        {"13460030045", {u8"挂饰-黑鹰坠落", DA13460030045, 4, 0}},
        {"13460030046", {u8"挂饰-水墨云图", DA13460030046, 5, 0}},
        {"13460030047", {u8"挂饰-钢铁意志", DA13460030047, 4, 0}},
        {"13460030048", {u8"挂饰-巳蛇", DA13460030048, 4, 0}},
        {"13460030049", {u8"挂饰-深海", DA13460030049, 4, 0}},
        {"13460030050", {u8"挂饰-风林火山", DA13460030050, 4, 0}},
        {"13460030051", {u8"挂饰-影锋", DA13460030051, 5, 0}},
        {"13460030052", {u8"挂饰-盾牌", DA13460030052, 4, 0}},
        {"13460030053", {u8"挂饰-春结", DA13460030053, 4, 0}},
        {"13460030054", {u8"挂饰-井盖", DA13460030054, 4, 0}},
        {"13460030055", {u8"挂饰-鸟窝", DA13460030055, 4, 0}},
        {"13460030056", {u8"挂饰-留声机", DA13460030056, 4, 0}},
        {"13460030065", {u8"挂饰-深海传说", DA13460030065, 5, 0}},
        {"13460030066", {u8"挂饰-彩蛋", DA13460030066, 4, 0}},
        {"13460030067", {u8"挂饰-旋刃飞行器", DA13460030067, 4, 0}},
        {"13460030068", {u8"挂饰-幻想曲", DA13460030068, 4, 0}},
        {"13460030069", {u8"挂饰-极速狂飙", DA13460030069, 4, 0}},
        {"13460030070", {u8"挂饰-流光铂影", DA13460030070, 4, 0}},
        {"13460030071", {u8"挂饰-秘银工艺", DA13460030071, 4, 0}},
        {"13460030072", {u8"挂饰-深空威胁", DA13460030072, 4, 0}},
        {"13460030073", {u8"挂饰-小羊", DA13460030073, 4, 0}},
        {"13460030074", {u8"挂饰-黑海", DA13460030074, 5, 0}},
        {"13460030075", {u8"挂饰-黎明警戒", DA13460030075, 4, 0}},
        {"13460030076", {u8"挂饰-工业审判", DA13460030076, 4, 0}},
        {"13460030077", {u8"挂饰-游乐场", DA13460030077, 4, 0}},
        {"13460030079", {u8"挂饰-深海传说", DA13460030079, 5, 0}},
        {"13460030088", {u8"挂饰-电击钻", DA13460030088, 4, 0}},
        {"13460030089", {u8"挂饰-狩猎时刻", DA13460030089, 4, 0}},
        {"13460030090", {u8"挂饰-零重力", DA13460030090, 4, 0}},
        {"13460030091", {u8"挂饰-黑金恶犬", DA13460030091, 4, 0}},
        {"13460030092", {u8"挂饰-黑", DA13460030092, 5, 0}},
        {"13460030094", {u8"挂饰-龙门币", DA13460030094, 4, 0}},
        {"13460030095", {u8"挂饰-特斯拉线圈", DA13460030095, 4, 0}},
        {"13460030097", {u8"挂饰-黑·天际线", DA13460030097, 5, 0}},
        {"13460030098", {u8"挂饰-阿米娅", DA13460030098, 4, 0}},
        {"13460030099", {u8"挂饰-来点薯条", DA13460030099, 4, 0}},
        {"13460030100", {u8"挂饰-快乐时间", DA13460030100, 4, 0}},
        {"13460030101", {u8"挂饰-悬赏令", DA13460030101, 4, 0}},
        {"13460030102", {u8"挂饰-北极星", DA13460030102, 5, 0}},
        {"13460030103", {u8"挂饰-小肥柴", DA13460030103, 4, 0}},
        {"13460030104", {u8"挂饰-狂徒子弹", DA13460030104, 4, 0}},
        {"13460030105", {u8"挂饰-几何解构", DA13460030105, 4, 0}},
        {"13460030106", {u8"挂饰-StoryBoard", DA13460030106, 4, 0}},
        {"13460030107", {u8"挂饰-无机神经元", DA13460030107, 4, 0}},
        {"13460030108", {u8"挂饰-晶石幻想", DA13460030108, 4, 0}},
        {"13460030117", {u8"挂饰-仪典匕首", DA13460030117, 4, 0}},
        {"13460030118", {u8"挂饰-骑士之心", DA13460030118, 4, 0}},
        {"13460030119", {u8"挂饰-牛角", DA13460030119, 4, 0}},
        {"13460030120", {u8"挂饰-阿萨拉狂热", DA13460030120, 4, 0}},
        {"13460030121", {u8"挂饰-密钥", DA13460030121, 4, 0}},
        {"13460030122", {u8"挂饰-大白鹅", DA13460030122, 4, 0}},
        {"13460030123", {u8"挂饰-起舞的女郎", DA13460030123, 3, 0}},
        {"13460030124", {u8"挂饰-关山难越", DA13460030124, 4, 0}},
        {"13460030125", {u8"挂饰-启程", DA13460030125, 4, 0}},
        {"13460030126", {u8"挂饰-指引星", DA13460030126, 4, 0}},
        {"13460030127", {u8"挂饰-非洲之心", DA13460030127, 6, 0}},
        {"13460030128", {u8"挂饰-死神玫瑰", DA13460030128, 4, 0}},
        {"13460030130", {u8"挂饰-哈夫克工业", DA13460030130, 4, 0}},
        {"13460030134", {u8"挂饰-能天使", DA13460030134, 5, 0}},
        {"13460030145", {u8"挂饰-猎鹰无人机", DA13460030145, 4, 0}},
        {"13460030146", {u8"挂饰-朋克摇滚", DA13460030146, 4, 0}},
        {"13460030148", {u8"挂饰-纵横", DA13460030148, 4, 0}},
        {"13460030149", {u8"挂饰-雪人", DA13460030149, 4, 0}},
        {"13460030150", {u8"挂饰-雪花", DA13460030150, 4, 0}},
        {"13460030151", {u8"挂饰-趣味文化", DA13460030151, 4, 0}},
        {"13460030152", {u8"挂饰-金属生命", DA13460030152, 4, 0}},
        {"13460030153", {u8"挂饰-冰封协议", DA13460030153, 4, 0}},
        {"13460030154", {u8"挂饰-狐狸", DA13460030154, 4, 0}},
        {"13460030155", {u8"挂饰-榫卯千机", DA13460030155, 4, 0}},
        {"13460030156", {u8"挂饰-绝对零度", DA13460030156, 4, 0}},
        {"13460040059", {u8"挂饰-星锁", DA13460040059, 4, 0}},
        {"13460040060", {u8"挂饰-洲洲荣光", DA13460040060, 4, 0}},
        {"13460040061", {u8"挂饰-深海探险", DA13460040061, 4, 0}},
        {"13460040062", {u8"挂饰-机械工程", DA13460040062, 4, 0}},
        {"13460040063", {u8"挂饰-咒厄魔龙", DA13460040063, 4, 0}},
        {"13460040078", {u8"挂饰-旧日密辛", DA13460040078, 4, 0}},
        {"13460040080", {u8"挂饰-猛火强攻", DA13460040080, 4, 0}},
        {"13460040081", {u8"挂饰-卓雅凶兽", DA13460040081, 4, 0}},
        {"13460040082", {u8"挂饰-死神玫瑰Mk.II", DA13460040082, 4, 0}},
        {"13460040083", {u8"挂饰-频段弧闪", DA13460040083, 4, 0}},
        {"13460040085", {u8"挂饰-南瓜收割者", DA13460040085, 4, 0}},
        {"13460040086", {u8"挂饰-骇客少女", DA13460040086, 4, 0}},
        {"13460040087", {u8"挂饰-周年庆", DA13460040087, 4, 0}},
        {"13460040096", {u8"挂饰-捣蛋鬼", DA13460040096, 4, 0}},
        {"13460040109", {u8"挂饰-刺激性烟雾弹", DA13460040109, 4, 0}},
        {"13460040157", {u8"挂饰-锦绣", DA13460040157, 4, 0}},
        {"13460040158", {u8"挂饰-Q版机器人", DA13460040158, 4, 0}},
        {"13460040159", {u8"挂饰-雪松", DA13460040159, 4, 0}},
        {"13460040160", {u8"挂饰-白鹰兵势", DA13460040160, 4, 0}},
        {"13460040161", {u8"挂饰-哈夫克精工", DA13460040161, 4, 0}},
        {"13460040162", {u8"挂饰-冥夜蔷薇", DA13460040162, 4, 0}},
        {"13460040178", {u8"挂饰-暗星", NULL, 4, 0}},
        {"13460040180", {u8"挂饰-序列新生", DA13460040180, 4, 0}},
        {"13460040181", {u8"挂饰-微缩蒸汽", DA13460040181, 4, 0}},
        {"13460040182", {u8"挂饰-激流狂欢", DA13460040182, 4, 0}},
        {"13460040183", {u8"挂饰-阿萨拉宣章", DA13460040183, 4, 0}},
        {"13460040184", {u8"挂饰-哈夫克科技", DA13460040184, 4, 0}},
        {"13460040185", {u8"挂饰-小狗“D-Woof”", DA13460040185, 4, 0}},
        {"13460040186", {u8"挂饰-罪棘铁冠", DA13460040186, 4, 0}},
        {"13460040187", {u8"挂饰-全域特勤", DA13460040187, 4, 0}},
        {"13460040188", {u8"挂饰-猎犬", DA13460040188, 4, 0}},
        {"13460040189", {u8"挂饰-幸运岩", DA13460040189, 4, 0}},
        {"13460040190", {u8"挂饰-玩转GTI", DA13460040190, 4, 0}},
        {"13460040191", {u8"挂饰-礼帽", DA13460040191, 4, 0}},
        {"13460040192", {u8"挂饰-集装箱", DA13460040192, 4, 0}},
        {"13460040193", {u8"挂饰-箭袋", DA13460040193, 4, 0}},
        {"13460040197", {u8"挂饰-烽火主宰", DA13460040197, 4, 0}},
        {"13460040198", {u8"挂饰-烽火主宰", DA13460040198, 4, 0}},
        {"13460040210", {u8"挂饰-阿萨拉精粹", DA13460040210, 4, 0}},
        {"13460040211", {u8"挂饰-神经漫游", DA13460040211, 4, 0}},
        {"13460040212", {u8"挂饰-铭艺", DA13460040212, 4, 0}},
        {"13460040213", {u8"挂饰-游园惊梦", DA13460040213, 4, 0}},
        {"13460040214", {u8"挂饰-苔藓", DA13460040214, 4, 0}},
        {"13460040215", {u8"挂饰-拾花", DA13460040215, 4, 0}},
        {"13460040216", {u8"挂饰-机械觉醒", DA13460040216, 4, 0}},
        {"13460040217", {u8"挂饰-竞无止境", DA13460040217, 4, 0}},
        {"13460040218", {u8"挂饰-夏日派对", DA13460040218, 4, 0}},
        {"13460040219", {u8"挂饰-三足炉", DA13460040219, 4, 0}},
        {"13460040220", {u8"挂饰-青花", DA13460040220, 4, 0}},
        {"13460040223", {u8"挂饰-王牌竞技", DA13460040223, 4, 0}},
        {"13460040224", {u8"挂饰-拆弹专家", DA13460040224, 4, 0}},
        {"13460040225", {u8"挂饰-风滚草", DA13460040225, 4, 0}},
        {"13460040226", {u8"挂饰-彩虹六号", DA13460040226, 4, 0}},
        {"13460040227", {u8"挂饰-无人机", DA13460040227, 4, 0}},
        {"13460040228", {u8"挂饰-阿尔法包", DA13460040228, 4, 0}},
        {"13460040229", {u8"挂饰-平安果", DA13460040229, 4, 0}},
        {"13460040230", {u8"挂饰-液氮", DA13460040230, 4, 0}},
        {"13460040231", {u8"挂饰-一包水泥", DA13460040231, 4, 0}},
        {"13460040232", {u8"挂饰-电动车电池", DA13460040232, 4, 0}},
        {"13460040233", {u8"挂饰-后妃耳环", DA13460040233, 4, 0}},
        {"13460040234", {u8"挂饰-马赛克灯台", DA13460040234, 4, 0}},
        {"13460040235", {u8"挂饰-靴子", DA13460040235, 4, 0}},
        {"13460040252", {u8"挂饰-破译器", DA13460040252, 4, 0}},
        {"13460040253", {u8"挂饰-巫蛊", DA13460040253, 4, 0}},
        {"13460040254", {u8"挂饰-开饭", DA13460040254, 4, 0}},
        {"13460040256", {u8"挂饰-天圆地方", DA13460040256, 4, 0}},
        {"13460040260", {u8"挂饰-白赤练", DA13460040260, 4, 0}},
        {"13460040262", {u8"挂饰-石溃新生", DA13460040262, 4, 0}},
        {"13460040263", {u8"挂饰-冰封颂歌", DA13460040263, 4, 0}},
        {"13460040265", {u8"挂饰-热浪信标", DA13460040265, 4, 0}},
        {"13460040266", {u8"挂饰-极夜烽火", DA13460040266, 4, 0}},
        {"13460040267", {u8"挂饰-星引", DA13460040267, 4, 0}},
        {"13460040269", {u8"挂饰-盾破手", DA13460040269, 4, 0}},
        {"13460040270", {u8"挂饰-追猎者", DA13460040270, 4, 0}},
        {"13460040271", {u8"挂饰-烈焰狮头", DA13460040271, 4, 0}},
        {"13460040272", {u8"挂饰-麋鹿", DA13460040272, 4, 0}},
        {"13460040273", {u8"挂饰-鸟雕", DA13460040273, 4, 0}},
        {"13460040274", {u8"挂饰-图腾箭矢", DA13460040274, 4, 0}},
        {"13460040275", {u8"挂饰-黄金饰章", DA13460040275, 4, 0}},
        {"13460040276", {u8"挂饰-太阳能板", DA13460040276, 4, 0}},
        {"13460040277", {u8"挂饰-炸弹", DA13460040277, 4, 0}},
        {"13460040287", {u8"挂饰-猎狐犬", DA13460040287, 4, 0}},
        {"13460050057", {u8"挂饰-安魂", DA13460050057, 5, 0}},
        {"13460050058", {u8"挂饰-世界", NULL, 5, 0}},
        {"13460050156", {u8"挂饰-信条", DA13460050156, 5, 0}},
        {"13460050157", {u8"挂饰-悠然茶歇", DA13460050157, 4, 0}},
        {"13460050158", {u8"挂饰-汤圆", DA13460050158, 4, 0}},
        {"13460050159", {u8"挂饰-北非蛋", DA13460050159, 4, 0}},
        {"13460050160", {u8"挂饰-饺子", DA13460050160, 4, 0}},
        {"13460050161", {u8"挂饰-卡皮巴拉", DA13460050161, 4, 0}},
        {"13460050162", {u8"挂饰-荼蘼", DA13460050162, 4, 0}},
        {"13460050163", {u8"挂饰-马到成功", DA13460050163, 4, 0}},
        {"13460050164", {u8"挂饰-植物温室", DA13460050164, 4, 0}},
        {"13460050165", {u8"挂饰-锦鲤", DA13460050165, 4, 0}},
        {"13460050166", {u8"挂饰-锦绣", DA13460050166, 4, 0}},
        {"13460050167", {u8"挂饰-点翠", DA13460050167, 4, 0}},
        {"13460050169", {u8"挂饰-贪吃鬼", DA13460050169, 4, 0}},
        {"13460050170", {u8"挂饰-缄花", DA13460050170, 4, 0}},
        {"13460050171", {u8"挂饰-腾驹驰春", DA13460050171, 4, 0}},
        {"13460050172", {u8"挂饰-像素风潮", DA13460050172, 4, 0}},
        {"13460050173", {u8"挂饰-夜莺", DA13460050173, 4, 0}},
        {"13460050174", {u8"挂饰-万金泪冠", DA13460050174, 4, 0}},
        {"13460050175", {u8"挂饰-年年有鱼", DA13460050175, 4, 0}},
        {"13460050176", {u8"挂饰-不羁人生", DA13460050176, 4, 0}},
        {"13460050177", {u8"挂饰-信风", DA13460050177, 4, 0}},
        {"13460050178", {u8"挂饰-暗星", DA13460050178, 5, 0}},
        {"13460050195", {u8"挂饰-坠星者", DA13460050195, 5, 0}},
        {"13460050196", {u8"挂饰-次声波干扰器", DA13460050196, 5, 0}},
        {"13460050207", {u8"挂饰-狂怒", DA13460050207, 5, 0}},
        {"13460050208", {u8"挂饰-挽歌", DA13460050208, 5, 0}},
        {"13460050209", {u8"挂饰-海洋之泪", DA13460050209, 6, 0}},
        {"13460050255", {u8"挂饰-重塑", DA13460050255, 5, 0}},
        {"13460050258", {u8"挂饰-雷霆之息", DA13460050258, 5, 0}},
        {"13460050259", {u8"挂饰-铃铛", DA13460050259, 5, 0}},
        {"13460050286", {u8"挂饰-裸蛇", DA13460050286, 5, 0}},
        {"13460060257", {u8"挂饰-钻石鱼子酱", DA13460060257, 6, 0}},
        {"13466430006", {u8"雄狮之盾", DA13466430006, 3, 0}},
        {"13466430108", {u8"乐队纪念", DA13466430108, 3, 0}},
        {"13466430116", {u8"阿萨拉徽章", DA13466430116, 3, 0}},
        {"13466430137", {u8"紧急会议", DA13466430137, 3, 0}},
        {"13466430158", {u8"紧急撤离", DA13466430158, 3, 0}},
        {"13466430166", {u8"麻将", DA13466430166, 3, 0}},
        {"13466430173", {u8"星象仪", DA13466430173, 3, 0}},
        {"13466430205", {u8"时间陀螺", DA13466430205, 3, 0}},
        {"13466430236", {u8"洲年蛋糕", DA13466430236, 3, 0}},
        {"13466430251", {u8"卢恩符石", DA13466430251, 3, 0}},
        {"13466440004", {u8"持剑者", DA13466440004, 4, 0}},
        {"13466440005", {u8"持盾者", DA13466440005, 4, 0}},
        {"13466440106", {u8"重装记者", DA13466440106, 4, 0}},
        {"13466440107", {u8"演出导演", DA13466440107, 4, 0}},
        {"13466440114", {u8"阿萨拉狙击兵", DA13466440114, 4, 0}},
        {"13466440115", {u8"阿萨拉霰弹兵", DA13466440115, 4, 0}},
        {"13466440136", {u8"诡影狙击兵", DA13466440136, 4, 0}},
        {"13466440140", {u8"诡影喷火兵", DA13466440140, 4, 0}},
        {"13466440156", {u8"暗行哨兵", DA13466440156, 4, 0}},
        {"13466440157", {u8"崩岩重炮", DA13466440157, 4, 0}},
        {"13466440164", {u8"福禄", DA13466440164, 4, 0}},
        {"13466440165", {u8"聚宝盆", DA13466440165, 4, 0}},
        {"13466440171", {u8"审判", DA13466440171, 4, 0}},
        {"13466440172", {u8"隐者", DA13466440172, 4, 0}},
        {"13466440203", {u8"时之书", DA13466440203, 4, 0}},
        {"13466440204", {u8"时间溶解", DA13466440204, 4, 0}},
        {"13466440237", {u8"洲小礼-牧羊人", DA13466440237, 4, 0}},
        {"13466440238", {u8"洲小礼-深蓝", DA13466440238, 4, 0}},
        {"13466440249", {u8"萨克斯短刀", DA13466440249, 4, 0}},
        {"13466440250", {u8"维京斧", DA13466440250, 4, 0}},
        {"13466450001", {u8"慵懒魔女", DA13466450001, 5, 0}},
        {"13466450002", {u8"王国之杖", DA13466450002, 5, 0}},
        {"13466450003", {u8"白王后", DA13466450003, 5, 0}},
        {"13466450008", {u8"王国利刃", DA13466450008, 5, 0}},
        {"13466450102", {u8"低音艺术家", DA13466450102, 5, 0}},
        {"13466450104", {u8"灵魂摇滚", DA13466450104, 5, 0}},
        {"13466450105", {u8"爆裂鼓声", DA13466450105, 5, 0}},
        {"13466450111", {u8"阿萨拉盾兵", DA13466450111, 5, 0}},
        {"13466450112", {u8"阿萨拉喷火兵", DA13466450112, 5, 0}},
        {"13466450113", {u8"阿萨拉机枪兵", DA13466450113, 5, 0}},
        {"13466450135", {u8"火箭玫瑰", DA13466450135, 5, 0}},
        {"13466450139", {u8"牛角威龙", DA13466450139, 5, 0}},
        {"13466450141", {u8"麦小鼠", DA13466450141, 5, 0}},
        {"13466450153", {u8"窃风密探", DA13466450153, 5, 0}},
        {"13466450154", {u8"赤霄游龙", DA13466450154, 5, 0}},
        {"13466450155", {u8"黄金视野", DA13466450155, 5, 0}},
        {"13466450160", {u8"摇钱树", DA13466450160, 5, 0}},
        {"13466450161", {u8"三足蟾", DA13466450161, 5, 0}},
        {"13466450162", {u8"狻猊", DA13466450162, 5, 0}},
        {"13466450163", {u8"祥龙", DA13466450163, 5, 0}},
        {"13466450168", {u8"星", DA13466450168, 5, 0}},
        {"13466450169", {u8"战车", DA13466450169, 5, 0}},
        {"13466450170", {u8"魔术师", DA13466450170, 5, 0}},
        {"13466450174", {u8"死神", DA13466450174, 5, 0}},
        {"13466450200", {u8"时间穿梭", DA13466450200, 5, 0}},
        {"13466450201", {u8"时间守护者", DA13466450201, 5, 0}},
        {"13466450202", {u8"时间牢笼", DA13466450202, 5, 0}},
        {"13466450206", {u8"时间沙漏", DA13466450206, 5, 0}},
        {"13466450239", {u8"洲小礼-银翼", DA13466450239, 5, 0}},
        {"13466450240", {u8"洲小礼-蝶", DA13466450240, 5, 0}},
        {"13466450241", {u8"洲小礼-蛊", DA13466450241, 5, 0}},
        {"13466450242", {u8"洲小礼-比特", DA13466450242, 5, 0}},
        {"13466450245", {u8"黄昏灾剑", DA13466450245, 5, 0}},
        {"13466450246", {u8"英灵归途", DA13466450246, 5, 0}},
        {"13466450247", {u8"众生庇障", DA13466450247, 5, 0}},
        {"13466450248", {u8"粉碎者", DA13466450248, 5, 0}},
        {"13466460007", {u8"毁灭之源", DA13466460007, 5, 0}},
        {"13466460101", {u8"骇客纪元", DA13466460101, 5, 0}},
        {"13466460103", {u8"黑暗摇滚", DA13466460103, 5, 0}},
        {"13466460109", {u8"余烬之影", DA13466460109, 5, 0}},
        {"13466460110", {u8"幸运鼠鼠", DA13466460110, 5, 0}},
        {"13466460138", {u8"肘击王", DA13466460138, 5, 0}},
        {"13466460142", {u8"统统拿走", DA13466460142, 5, 0}},
        {"13466460152", {u8"黑夜猎手", DA13466460152, 5, 0}},
        {"13466460159", {u8"财神到", DA13466460159, 5, 0}},
        {"13466460167", {u8"命运之轮", DA13466460167, 5, 0}},
        {"13466460199", {u8"时间罗盘", DA13466460199, 5, 0}},
        {"13466460243", {u8"洲年惊喜盒", DA13466460243, 5, 0}},
        {"13466460244", {u8"芬里尔", DA13466460244, 5, 0}},
        {"13470000002", {u8"复合弓增强弓弦", DA13470000002, 4, 30712}},
        {"13480000002", {u8"竞赛级撒放器", NULL, 4, 19224}},
        {"13500000002", {u8"复合弓竞赛箭台", DA13500000002, 4, 25671}},
        {"13510000001", {u8"复合弓竞赛平衡杆", DA13510000001, 4, 11735}},
        {"13510000002", {u8"复合弓稳定平衡杆", DA13510000002, 4, 11700}},
        {"13520000002", {u8"杠杆式步枪蜂鸟杠杆", DA13520000002, 4, 9921}},
        {"13520000003", {u8"杠杆式步枪犀牛杠杆", DA13520000003, 4, 9921}},
        {"13530000001", {u8"杠杆式步枪子弹袋", DA13530000001, 2, 5291}},
        {"13540000002", {u8"AR重型握把片", DA13540000002, 4, 33311}},
        {"13540000003", {u8"AR轻薄握把片", DA13540000003, 4, 33261}},
        {"13550000001", {u8"12 Gauge 龙息弹", NULL, 4, 0}},
        {"13550000002", {u8"12 Gauge 独头 AP-20", NULL, 4, 0}},
        {"13550000003", {u8".300 BLK TIV", NULL, 4, 0}},
        {"13550000004", {u8"5.56x45mm CINDER", NULL, 4, 0}},
        {"13560000002", {u8"HVK旋风强化导气", DA13560000002, 4, 25671}},
        {"13570000002", {u8"灰标鱼线", DA13570000002, 2, 0}},
        {"13570000003", {u8"25磅鱼线", DA13570000003, 3, 0}},
        {"13570000004", {u8"40磅鱼线", DA13570000004, 4, 0}},
        {"13570000005", {u8"60镑鱼线", DA13570000005, 5, 0}},
        {"13570000006", {u8"琥珀鱼线", DA13570000006, 6, 0}},
        {"13580000002", {u8"2000H高速纺车轮", DA13580000002, 2, 0}},
        {"13580000003", {u8"2500D强刹纺车轮", DA13580000003, 3, 0}},
        {"13580000004", {u8"3000XH极速纺车轮", DA13580000004, 4, 0}},
        {"13580000005", {u8"4000D重刹纺车轮", DA13580000005, 5, 0}},
        {"13990900000", {u8"RPG火箭弹", NULL, 4, 1}},

        // 药品与消耗品
        {"14020000001", {u8"简易注射器", DA14020000001, 1, 1513}},
        {"14020000002", {u8"车载急救包", DA14020000002, 1, 2917}},
        {"14020000003", {u8"强效注射器", DA14020000003, 2, 5505}},
        {"14020000004", {u8"野战急救包", DA14020000004, 3, 8986}},
        {"14020000005", {u8"户外医疗箱", DA14020000005, 4, 22905}},
        {"14020000006", {u8"战地医疗箱", DA14020000006, 5, 56601}},
        {"14030000001", {u8"简易手术包", DA14030000001, 1, 2250}},
        {"14030000002", {u8"战术快拆手术包", DA14030000002, 2, 7143}},
        {"14030000003", {u8"DEK野战手术包", DA14030000003, 4, 17500}},
        {"14040000001", {u8"CAT止血带", DA14040000001, 1, 2400}},
        {"14040000002", {u8"弹力绷带", DA14040000002, 1, 1000}},
        {"14050000001", {u8"缓释止痛片", DA14050000001, 1, 1875}},
        {"14050000002", {u8"瓶装抗生素", DA14050000002, 2, 6070}},
        {"14050000003", {u8"DVE止疼片", DA14050000003, 4, 15691}},
        {"14060000001", {u8"精密头盔维修包", DA14060000001, 5, 65775}},
        {"14060000002", {u8"精密护甲维修包", DA14060000002, 5, 125280}},
        {"14060000003", {u8"高级头盔维修组合", DA14060000003, 6, 188200}},
        {"14060000004", {u8"高级护甲维修组合", DA14060000004, 6, 226600}},
        {"14060000005", {u8"标准头盔维修包", DA14060000005, 4, 28900}},
        {"14060000006", {u8"标准护甲维修包", DA14060000006, 4, 42375}},
        {"14060000007", {u8"自制头盔维修包", DA14060000007, 3, 14067}},
        {"14060000008", {u8"自制护甲维修包", DA14060000008, 3, 17730}},
        {"14070000001", {u8"M1肌肉强化针", DA14070000001, 3, 7500}},
        {"14070000002", {u8"兵种加速针剂", NULL, 4, 19039}},
        {"14070000003", {u8"M2肌肉注射剂", DA14070000003, 4, 12500}},
        {"14070000004", {u8"感知激活针", DA14070000004, 3, 9000}},
        {"14070000005", {u8"感知强化剂", DA14070000005, 4, 15000}},
        {"14070000006", {u8"体能激活针", DA14070000006, 3, 11250}},
        {"14070000007", {u8"体能强化剂", DA14070000007, 4, 24375}},
        {"14070000008", {u8"OE2战斗兴奋剂", DA14070000008, 3, 9563}},
        {"14070000009", {u8"去甲肾上腺素", DA14070000009, 3, 5500}},
        {"14070000010", {u8"神秘针剂", DA14070000010, 6, 5500}},
        {"14070000011", {u8"强心针", NULL, 3, 5500}},
        {"14070000013", {u8"实验型铁幕神经催化剂", DA14070000013, 5, 15000}},
        {"14070000014", {u8"渡鸦之影混合萃取物", DA14070000014, 5, 15000}},
        {"14070000015", {u8"试制疯狂化合物", DA14070000015, 5, 15000}},
        {"14070000016", {u8"普罗透斯干扰器", DA14070000016, 4, 24300}},
        {"14070000017", {u8"特殊装备补给", DA14070000017, 4, 90000}},
        {"14070000018", {u8"哈夫克脑机液-“超体”", DA14070000018, 5, 15000}},
        {"14070000019", {u8"哈夫克端脑止疼剂", DA14070000019, 5, 15000}},
        {"14070000020", {u8"阿萨拉劣化管损药剂", NULL, 3, 6616}},
        {"14110000001", {u8"薯薯牌烟花", DA14110000001, 5, 12800}},
        {"14110000002", {u8"布豪导弹", DA14110000002, 4, 8000}},
        {"14110000003", {u8"好运爆红烟花", DA14110000003, 5, 12800}},
        {"14990000001", {u8"Relink脑机", DA14990000001, 5, 5000}},
        {"14990000005", {u8"怦然心动", DA14990000005, 5, 1000}},
        {"14990000006", {u8"空岛", DA14990000006, 5, 1000}},
        {"14990000007", {u8"星光熠熠", DA14990000007, 5, 1000}},
        {"14990000008", {u8"漫长告别", DA14990000008, 5, 1000}},
        {"14990000009", {u8"空山灵雨", DA14990000009, 5, 1000}},
        {"14990000010", {u8"郁金香", DA14990000010, 5, 1000}},
        {"14990000011", {u8"关山难越", DA14990000011, 5, 1000}},
        {"14990000012", {u8"嗨棒", DA14990000012, 5, 1000}},
        {"14990000013", {u8"野玫瑰", DA14990000013, 5, 1000}},
        {"14990000014", {u8"迷雾晨", DA14990000014, 5, 1000}},
        {"14990000015", {u8"阿萨拉风情", DA14990000015, 5, 1000}},
        {"14990000016", {u8"雷斯舞步", DA14990000016, 5, 1000}},
        {"14990000017", {u8"金色清爽", DA14990000017, 4, 750}},
        {"14990000018", {u8"清晨露珠", DA14990000018, 4, 750}},
        {"14990000019", {u8"清风", DA14990000019, 4, 750}},
        {"14990000020", {u8"和风", DA14990000020, 4, 750}},
        {"14990000021", {u8"醇甜交响", DA14990000021, 4, 750}},
        {"14990000022", {u8"清雅甘露", DA14990000022, 4, 750}},
        {"14990000023", {u8"细腻芬芳", DA14990000023, 4, 750}},
        {"14990000024", {u8"迷人甘露", DA14990000024, 4, 750}},
        {"14990000025", {u8"清雅柠韵", DA14990000025, 4, 750}},
        {"14990000026", {u8"气泡轻盈", DA14990000026, 4, 750}},
        {"14990000027", {u8"清爽醇逸", DA14990000027, 4, 750}},
        {"14990000028", {u8"醇泡交融", DA14990000028, 4, 750}},
        {"14990000029", {u8"杜松特调", DA14990000029, 3, 500}},
        {"14990000030", {u8"杜松特调", DA14990000030, 3, 500}},
        {"14990000031", {u8"杜松特调", DA14990000031, 3, 500}},
        {"14990000032", {u8"杜松特调", DA14990000032, 3, 500}},
        {"14990000033", {u8"杜松特调", DA14990000033, 3, 500}},
        {"14990000034", {u8"杜松特调", DA14990000034, 3, 500}},
        {"14990000035", {u8"杜松蔓越莓特调", DA14990000035, 3, 500}},
        {"14990000036", {u8"杜松橙汁特调", DA14990000036, 3, 500}},
        {"14990000037", {u8"杜松可乐特调", DA14990000037, 3, 500}},
        {"14990000038", {u8"杜松蔓越莓特调", DA14990000038, 3, 500}},
        {"14990000039", {u8"杜松蔓越莓特调", DA14990000039, 3, 500}},
        {"14990000040", {u8"杜松橙汁特调", DA14990000040, 3, 500}},
        {"14990000041", {u8"杜松橙汁特调", DA14990000041, 3, 500}},
        {"14990000042", {u8"杜松可乐特调", DA14990000042, 3, 500}},
        {"14990000043", {u8"杜松可乐特调", DA14990000043, 3, 500}},
        {"14990000044", {u8"启程", DA14990000044, 4, 750}},
        {"14990000045", {u8"晨曦", DA14990000045, 4, 750}},
        {"14990000046", {u8"红色梦境", DA14990000046, 4, 750}},
        {"14990000047", {u8"黄昏", DA14990000047, 4, 750}},
        {"14990000048", {u8"醇厚红韵", DA14990000048, 4, 750}},
        {"14990000049", {u8"红叶纷飞", DA14990000049, 4, 750}},
        {"14990000050", {u8"赤焰", DA14990000050, 4, 750}},
        {"14990000051", {u8"余晖", DA14990000051, 4, 750}},
        {"14990000052", {u8"柑橘晨露", DA14990000052, 4, 750}},
        {"14990000053", {u8"甜蜜微风", DA14990000053, 4, 750}},
        {"14990000054", {u8"幻境", DA14990000054, 4, 750}},
        {"14990000055", {u8"泡影", DA14990000055, 4, 750}},
        {"14990000056", {u8"琥珀特调", DA14990000056, 3, 500}},
        {"14990000057", {u8"琥珀特调", DA14990000057, 3, 500}},
        {"14990000058", {u8"琥珀可乐特调", DA14990000058, 3, 500}},
        {"14990000059", {u8"琥珀蔓越莓特调", DA14990000059, 3, 500}},
        {"14990000060", {u8"琥珀橙汁特调", DA14990000060, 3, 500}},
        {"14990000061", {u8"琥珀柠檬特调", DA14990000061, 3, 500}},
        {"14990000062", {u8"琥珀气泡特调", DA14990000062, 3, 500}},
        {"14990000063", {u8"琥珀蔓越莓特调", DA14990000063, 3, 500}},
        {"14990000064", {u8"琥珀橙汁特调", DA14990000064, 3, 500}},
        {"14990000065", {u8"琥珀可乐特调", DA14990000065, 3, 500}},
        {"14990000066", {u8"琥珀可乐特调", DA14990000066, 3, 500}},
        {"14990000067", {u8"琥珀气泡特调", DA14990000067, 3, 500}},
        {"14990000068", {u8"琥珀气泡特调", DA14990000068, 3, 500}},
        {"14990000069", {u8"琥珀柠檬特调", DA14990000069, 3, 500}},
        {"14990000070", {u8"红色狂欢", DA14990000070, 4, 750}},
        {"14990000071", {u8"酸甜交织", DA14990000071, 4, 750}},
        {"14990000072", {u8"黑色魅力", DA14990000072, 4, 750}},
        {"14990000073", {u8"莓果乐", DA14990000073, 4, 750}},
        {"14990000074", {u8"繁星", DA14990000074, 4, 750}},
        {"14990000075", {u8"可乐风暴", DA14990000075, 4, 750}},
        {"14990000076", {u8"柠檬之吻", DA14990000076, 4, 750}},
        {"14990000077", {u8"甜蜜旋律", DA14990000077, 4, 750}},
        {"14990000078", {u8"蜜语", DA14990000078, 4, 750}},
        {"14990000079", {u8"薄荷清橙", DA14990000079, 4, 750}},
        {"14990000080", {u8"碳酸狂欢", DA14990000080, 4, 750}},
        {"14990000081", {u8"柠乐缤纷", DA14990000081, 4, 750}},
        {"14990000082", {u8"清逸特调", DA14990000082, 3, 500}},
        {"14990000083", {u8"清逸特调", DA14990000083, 3, 500}},
        {"14990000084", {u8"清逸特调", DA14990000084, 3, 500}},
        {"14990000085", {u8"清逸特调", DA14990000085, 3, 500}},
        {"14990000086", {u8"清逸特调", DA14990000086, 3, 500}},
        {"14990000087", {u8"清逸特调", DA14990000087, 3, 500}},
        {"14990000088", {u8"清逸柠檬特调", DA14990000088, 3, 500}},
        {"14990000089", {u8"清逸柠檬特调", DA14990000089, 3, 500}},
        {"14990000090", {u8"清逸蔓越莓特调", DA14990000090, 3, 500}},
        {"14990000091", {u8"清逸橙汁特调", DA14990000091, 3, 500}},
        {"14990000092", {u8"清逸橙汁特调", DA14990000092, 3, 500}},
        {"14990000093", {u8"清逸可乐特调", DA14990000093, 3, 500}},
        {"14990000094", {u8"清逸糖浆特调", DA14990000094, 3, 500}},
        {"14990000095", {u8"清逸糖浆特调", DA14990000095, 3, 500}},
        {"14990000096", {u8"清逸糖浆特调", DA14990000096, 3, 500}},
        {"14990000097", {u8"清逸柠檬特调", DA14990000097, 3, 500}},
        {"14990000098", {u8"清逸气泡特调", DA14990000098, 3, 500}},
        {"14990000099", {u8"活力四溢", DA14990000099, 4, 750}},
        {"14990000100", {u8"清雅柠味", DA14990000100, 4, 750}},
        {"14990000101", {u8"轻盈柠香", DA14990000101, 4, 750}},
        {"14990000102", {u8"醇香柠韵", DA14990000102, 4, 750}},
        {"14990000103", {u8"甜蜜时光", DA14990000103, 4, 750}},
        {"14990000104", {u8"经典交响", DA14990000104, 4, 750}},
        {"14990000105", {u8"醇香晨露", DA14990000105, 4, 750}},
        {"14990000106", {u8"甜蜜海韵", DA14990000106, 4, 750}},
        {"14990000107", {u8"柔情岁月", DA14990000107, 4, 750}},
        {"14990000108", {u8"柠香海韵", DA14990000108, 4, 750}},
        {"14990000109", {u8"夏韵", DA14990000109, 4, 750}},
        {"14990000110", {u8"清逸风情", DA14990000110, 4, 750}},
        {"14990000111", {u8"糖蜜特调", DA14990000111, 3, 500}},
        {"14990000112", {u8"糖蜜特调", DA14990000112, 3, 500}},
        {"14990000113", {u8"糖蜜特调", DA14990000113, 3, 500}},
        {"14990000114", {u8"糖蜜特调", DA14990000114, 3, 500}},
        {"14990000115", {u8"糖蜜蔓越莓特调", DA14990000115, 3, 500}},
        {"14990000116", {u8"糖蜜橙汁特调", DA14990000116, 3, 500}},
        {"14990000117", {u8"糖蜜可乐特调", DA14990000117, 3, 500}},
        {"14990000118", {u8"糖蜜气泡特调", DA14990000118, 3, 500}},
        {"14990000119", {u8"糖蜜蔓越莓特调", DA14990000119, 3, 500}},
        {"14990000120", {u8"糖蜜橙汁特调", DA14990000120, 3, 500}},
        {"14990000121", {u8"糖蜜橙汁特调", DA14990000121, 3, 500}},
        {"14990000122", {u8"糖蜜气泡特调", DA14990000122, 3, 500}},
        {"14990000123", {u8"糖蜜气泡特调", DA14990000123, 3, 500}},
        {"14990000124", {u8"清逸柠檬特调", DA14990000124, 6, 88888}},
        {"14990000125", {u8"清逸柠檬特调", DA14990000125, 6, 88888}},
        {"14990000126", {u8"清逸柠檬特调", DA14990000126, 6, 88888}},
        {"14990000127", {u8"清逸蔓越莓特调", DA14990000127, 6, 88888}},
        {"14990000128", {u8"清逸蔓越莓特调", DA14990000128, 6, 88888}},
        {"14990000129", {u8"清逸蔓越莓特调", DA14990000129, 6, 88888}},
        {"14990000130", {u8"清逸橙汁特调", DA14990000130, 6, 88888}},
        {"14990000131", {u8"清逸橙汁特调", DA14990000131, 6, 88888}},
        {"14990000132", {u8"清逸橙汁特调", DA14990000132, 6, 88888}},
        {"14990000133", {u8"清逸可乐特调", DA14990000133, 6, 88888}},
        {"14990000134", {u8"清逸可乐特调", DA14990000134, 6, 88888}},
        {"14990000135", {u8"清逸糖浆特调", DA14990000135, 6, 88888}},
        {"14990000136", {u8"清逸糖浆特调", DA14990000136, 6, 88888}},
        {"14990000137", {u8"清逸糖浆特调", DA14990000137, 6, 88888}},
        {"14990000138", {u8"清逸糖浆特调", DA14990000138, 6, 88888}},
        {"14990000139", {u8"清逸柠檬特调", DA14990000139, 6, 88888}},
        {"14990000140", {u8"清逸柠檬特调", DA14990000140, 6, 88888}},
        {"14990000141", {u8"清逸柠檬特调", DA14990000141, 6, 88888}},
        {"14990000142", {u8"清逸气泡特调", DA14990000142, 6, 88888}},
        {"14990000143", {u8"清逸气泡特调", DA14990000143, 6, 88888}},
        {"14990000144", {u8"清逸气泡特调", DA14990000144, 6, 88888}},
        {"14990000145", {u8"杜松蔓越莓特调", DA14990000145, 6, 88888}},
        {"14990000146", {u8"杜松橙汁特调", DA14990000146, 6, 88888}},
        {"14990000147", {u8"杜松可乐特调", DA14990000147, 6, 88888}},
        {"14990000148", {u8"杜松蔓越莓特调", DA14990000148, 6, 88888}},
        {"14990000149", {u8"杜松蔓越莓特调", DA14990000149, 6, 88888}},
        {"14990000150", {u8"杜松可乐特调", DA14990000150, 6, 88888}},
        {"14990000151", {u8"杜松蔓越莓特调", DA14990000151, 6, 88888}},
        {"14990000152", {u8"杜松蔓越莓特调", DA14990000152, 6, 88888}},
        {"14990000153", {u8"杜松蔓越莓特调", DA14990000153, 6, 88888}},
        {"14990000154", {u8"杜松蔓越莓特调", DA14990000154, 6, 88888}},
        {"14990000155", {u8"杜松蔓越莓特调", DA14990000155, 6, 88888}},
        {"14990000156", {u8"杜松橙汁特调", DA14990000156, 6, 88888}},
        {"14990000157", {u8"杜松橙汁特调", DA14990000157, 6, 88888}},
        {"14990000158", {u8"杜松橙汁特调", DA14990000158, 6, 88888}},
        {"14990000159", {u8"杜松橙汁特调", DA14990000159, 6, 88888}},
        {"14990000160", {u8"杜松橙汁特调", DA14990000160, 6, 88888}},
        {"14990000161", {u8"杜松可乐特调", DA14990000161, 6, 88888}},
        {"14990000162", {u8"杜松可乐特调", DA14990000162, 6, 88888}},
        {"14990000163", {u8"杜松可乐特调", DA14990000163, 6, 88888}},
        {"14990000164", {u8"杜松可乐特调", DA14990000164, 6, 88888}},
        {"14990000165", {u8"杜松可乐特调", DA14990000165, 6, 88888}},
        {"14990000166", {u8"琥珀可乐特调", DA14990000166, 6, 88888}},
        {"14990000167", {u8"琥珀蔓越莓特调", DA14990000167, 6, 88888}},
        {"14990000168", {u8"琥珀橙汁特调", DA14990000168, 6, 88888}},
        {"14990000169", {u8"琥珀柠檬特调", DA14990000169, 6, 88888}},
        {"14990000170", {u8"琥珀气泡特调", DA14990000170, 6, 88888}},
        {"14990000171", {u8"琥珀蔓越莓特调", DA14990000171, 6, 88888}},
        {"14990000172", {u8"琥珀气泡特调", DA14990000172, 6, 88888}},
        {"14990000173", {u8"琥珀橙汁特调", DA14990000173, 6, 88888}},
        {"14990000174", {u8"琥珀气泡特调", DA14990000174, 6, 88888}},
        {"14990000175", {u8"琥珀可乐特调", DA14990000175, 6, 88888}},
        {"14990000176", {u8"琥珀可乐特调", DA14990000176, 6, 88888}},
        {"14990000177", {u8"琥珀可乐特调", DA14990000177, 6, 88888}},
        {"14990000178", {u8"琥珀可乐特调", DA14990000178, 6, 88888}},
        {"14990000179", {u8"琥珀可乐特调", DA14990000179, 6, 88888}},
        {"14990000180", {u8"琥珀柠檬特调", DA14990000180, 6, 88888}},
        {"14990000181", {u8"琥珀气泡特调", DA14990000181, 6, 88888}},
        {"14990000182", {u8"琥珀柠檬特调", DA14990000182, 6, 88888}},
        {"14990000183", {u8"琥珀气泡特调", DA14990000183, 6, 88888}},
        {"14990000184", {u8"琥珀气泡特调", DA14990000184, 6, 88888}},
        {"14990000185", {u8"琥珀气泡特调", DA14990000185, 6, 88888}},
        {"14990000186", {u8"琥珀气泡特调", DA14990000186, 6, 88888}},
        {"14990000187", {u8"糖蜜蔓越莓特调", DA14990000187, 6, 88888}},
        {"14990000188", {u8"糖蜜橙汁特调", DA14990000188, 6, 88888}},
        {"14990000189", {u8"糖蜜蔓越莓特调", DA14990000189, 6, 88888}},
        {"14990000190", {u8"糖蜜蔓越莓特调", DA14990000190, 6, 88888}},
        {"14990000191", {u8"糖蜜可乐特调", DA14990000191, 6, 88888}},
        {"14990000192", {u8"糖蜜气泡特调", DA14990000192, 6, 88888}},
        {"14990000193", {u8"糖蜜蔓越莓特调", DA14990000193, 6, 88888}},
        {"14990000194", {u8"糖蜜蔓越莓特调", DA14990000194, 6, 88888}},
        {"14990000195", {u8"糖蜜蔓越莓特调", DA14990000195, 6, 88888}},
        {"14990000196", {u8"糖蜜蔓越莓特调", DA14990000196, 6, 88888}},
        {"14990000197", {u8"糖蜜蔓越莓特调", DA14990000197, 6, 88888}},
        {"14990000198", {u8"糖蜜橙汁特调", DA14990000198, 6, 88888}},
        {"14990000199", {u8"糖蜜橙汁特调", DA14990000199, 6, 88888}},
        {"14990000200", {u8"糖蜜橙汁特调", DA14990000200, 6, 88888}},
        {"14990000201", {u8"糖蜜橙汁特调", DA14990000201, 6, 88888}},
        {"14990000202", {u8"糖蜜橙汁特调", DA14990000202, 6, 88888}},
        {"14990000203", {u8"糖蜜可乐特调", DA14990000203, 6, 88888}},
        {"14990000204", {u8"糖蜜气泡特调", DA14990000204, 6, 88888}},
        {"14990000205", {u8"糖蜜气泡特调", DA14990000205, 6, 88888}},
        {"14990000206", {u8"糖蜜气泡特调", DA14990000206, 6, 88888}},
        {"14990000207", {u8"糖蜜气泡特调", DA14990000207, 6, 88888}},
        {"14990000208", {u8"清逸特调", DA14990000208, 3, 500}},
        {"14990000209", {u8"清逸特调", DA14990000209, 3, 500}},
        {"14990000210", {u8"清逸特调", DA14990000210, 3, 500}},
        {"14990000211", {u8"清逸柠檬特调", DA14990000211, 3, 500}},
        {"14990000212", {u8"清逸蔓越莓特调", DA14990000212, 3, 500}},
        {"14990000213", {u8"清逸蔓越莓特调", DA14990000213, 3, 500}},
        {"14990000214", {u8"清逸橙汁特调", DA14990000214, 3, 500}},
        {"14990000215", {u8"清逸可乐特调", DA14990000215, 3, 500}},
        {"14990000216", {u8"清逸糖浆特调", DA14990000216, 3, 500}},
        {"14990000217", {u8"清逸柠檬特调", DA14990000217, 3, 500}},
        {"14990000218", {u8"清逸柠檬特调", DA14990000218, 3, 500}},
        {"14990000219", {u8"清逸气泡特调", DA14990000219, 3, 500}},
        {"14990000220", {u8"清逸气泡特调", DA14990000220, 3, 500}},
        {"14990000221", {u8"杜松特调", DA14990000221, 3, 500}},
        {"14990000222", {u8"杜松特调", DA14990000222, 3, 500}},
        {"14990000223", {u8"杜松特调", DA14990000223, 3, 500}},
        {"14990000224", {u8"杜松蔓越莓特调", DA14990000224, 3, 500}},
        {"14990000225", {u8"杜松蔓越莓特调", DA14990000225, 3, 500}},
        {"14990000226", {u8"杜松蔓越莓特调", DA14990000226, 3, 500}},
        {"14990000227", {u8"杜松蔓越莓特调", DA14990000227, 3, 500}},
        {"14990000228", {u8"杜松蔓越莓特调", DA14990000228, 3, 500}},
        {"14990000229", {u8"杜松橙汁特调", DA14990000229, 3, 500}},
        {"14990000230", {u8"杜松橙汁特调", DA14990000230, 3, 500}},
        {"14990000231", {u8"杜松橙汁特调", DA14990000231, 3, 500}},
        {"14990000232", {u8"杜松可乐特调", DA14990000232, 3, 500}},
        {"14990000233", {u8"杜松可乐特调", DA14990000233, 3, 500}},
        {"14990000234", {u8"杜松可乐特调", DA14990000234, 3, 500}},
        {"14990000235", {u8"杜松可乐特调", DA14990000235, 3, 500}},
        {"14990000236", {u8"琥珀特调", DA14990000236, 3, 500}},
        {"14990000237", {u8"琥珀特调", DA14990000237, 3, 500}},
        {"14990000238", {u8"琥珀特调", DA14990000238, 3, 500}},
        {"14990000239", {u8"琥珀特调", DA14990000239, 3, 500}},
        {"14990000240", {u8"琥珀特调", DA14990000240, 3, 500}},
        {"14990000241", {u8"琥珀特调", DA14990000241, 3, 500}},
        {"14990000242", {u8"琥珀特调", DA14990000242, 3, 500}},
        {"14990000243", {u8"琥珀可乐特调", DA14990000243, 3, 500}},
        {"14990000244", {u8"琥珀可乐特调", DA14990000244, 3, 500}},
        {"14990000245", {u8"琥珀可乐特调", DA14990000245, 3, 500}},
        {"14990000246", {u8"琥珀柠檬特调", DA14990000246, 3, 500}},
        {"14990000247", {u8"琥珀气泡特调", DA14990000247, 3, 500}},
        {"14990000248", {u8"琥珀气泡特调", DA14990000248, 3, 500}},
        {"14990000249", {u8"琥珀气泡特调", DA14990000249, 3, 500}},
        {"14990000250", {u8"琥珀气泡特调", DA14990000250, 3, 500}},
        {"14990000251", {u8"琥珀气泡特调", DA14990000251, 3, 500}},
        {"14990000252", {u8"糖蜜特调", DA14990000252, 3, 500}},
        {"14990000253", {u8"糖蜜特调", DA14990000253, 3, 500}},
        {"14990000254", {u8"糖蜜特调", DA14990000254, 3, 500}},
        {"14990000255", {u8"糖蜜特调", DA14990000255, 3, 500}},
        {"14990000256", {u8"糖蜜特调", DA14990000256, 3, 500}},
        {"14990000257", {u8"糖蜜橙汁特调", DA14990000257, 3, 500}},
        {"14990000258", {u8"糖蜜可乐特调", DA14990000258, 3, 500}},
        {"14990000259", {u8"糖蜜气泡特调", DA14990000259, 3, 500}},
        {"14990000260", {u8"糖蜜蔓越莓特调", DA14990000260, 3, 500}},
        {"14990000261", {u8"糖蜜蔓越莓特调", DA14990000261, 3, 500}},
        {"14990000262", {u8"糖蜜蔓越莓特调", DA14990000262, 3, 500}},
        {"14990000263", {u8"糖蜜蔓越莓特调", DA14990000263, 3, 500}},
        {"14990000264", {u8"糖蜜蔓越莓特调", DA14990000264, 3, 500}},
        {"14990000265", {u8"糖蜜蔓越莓特调", DA14990000265, 3, 500}},
        {"14990000266", {u8"糖蜜橙汁特调", DA14990000266, 3, 500}},
        {"14990000267", {u8"糖蜜橙汁特调", DA14990000267, 3, 500}},
        {"14990000268", {u8"糖蜜气泡特调", DA14990000268, 3, 500}},
        {"14990000269", {u8"怦然心动", DA14990000269, 6, 1500}},
        {"14990000270", {u8"空岛", DA14990000270, 6, 1500}},
        {"14990000271", {u8"星光熠熠", DA14990000271, 6, 1500}},
        {"14990000272", {u8"漫长告别", DA14990000272, 6, 1500}},
        {"14990000273", {u8"空山灵雨", DA14990000273, 6, 1500}},
        {"14990000274", {u8"郁金香", DA14990000274, 6, 1500}},
        {"14990000275", {u8"关山难越", DA14990000275, 6, 1500}},
        {"14990000276", {u8"嗨棒", DA14990000276, 6, 1500}},
        {"14990000277", {u8"野玫瑰", DA14990000277, 6, 1500}},
        {"14990000278", {u8"迷雾晨", DA14990000278, 6, 1500}},
        {"14990000279", {u8"阿萨拉风情", DA14990000279, 6, 1500}},
        {"14990000280", {u8"雷斯舞步", DA14990000280, 6, 1500}},
        {"14990000281", {u8"神秘脑机Ⅰ型", DA14990000281, 5, 12500}},
        {"14990000282", {u8"神秘脑机Ⅱ型", DA14990000282, 5, 5000}},
        {"14990000283", {u8"天才少年", DA14990000283, 6, 1500}},
        {"14990000284", {u8"天才少年", DA14990000284, 5, 1000}},
        {"14990000285", {u8"溪露", DA14990000285, 4, 750}},
        {"14990000286", {u8"银松雪语", DA14990000286, 4, 750}},
        {"14990000287", {u8"松涧清泉", DA14990000287, 4, 750}},
        {"14990000288", {u8"晨露", DA14990000288, 4, 750}},
        {"14990000289", {u8"阿萨拉机枪兵特调", DA14990000289, 3, 500}},
        {"14990000290", {u8"阿萨拉机枪兵特调", DA14990000290, 3, 500}},
        {"14990000291", {u8"阿萨拉机枪兵特调", DA14990000291, 3, 500}},
        {"14990000292", {u8"阿萨拉机枪兵特调", DA14990000292, 3, 500}},
        {"14990000293", {u8"阿萨拉机枪兵特调", DA14990000293, 3, 500}},
        {"14990000294", {u8"阿萨拉机枪兵特调", DA14990000294, 3, 500}},
        {"14990000295", {u8"阿萨拉机枪兵特调", DA14990000295, 3, 500}},
        {"14990000296", {u8"阿萨拉机枪兵特调", DA14990000296, 3, 500}},
        {"14990000297", {u8"阿萨拉机枪兵特调", DA14990000297, 3, 500}},
        {"14990000298", {u8"阿萨拉机枪兵特调", DA14990000298, 3, 500}},
        {"14990000299", {u8"不朽", DA14990000299, 6, 1500}},
        {"14990000300", {u8"不朽", DA14990000300, 5, 1000}},
        {"14990000301", {u8"焦糖潮汐", DA14990000301, 4, 750}},
        {"14990000302", {u8"阳光号", DA14990000302, 4, 750}},
        {"14990000303", {u8"甘蔗林", DA14990000303, 4, 750}},
        {"14990000304", {u8"夕照珊瑚海", DA14990000304, 4, 750}},
        {"14990000305", {u8"阿萨拉盾兵特调", DA14990000305, 3, 500}},
        {"14990000306", {u8"阿萨拉盾兵特调", DA14990000306, 3, 500}},
        {"14990000307", {u8"阿萨拉盾兵特调", DA14990000307, 3, 500}},
        {"14990000308", {u8"阿萨拉盾兵特调", DA14990000308, 3, 500}},
        {"14990000309", {u8"阿萨拉盾兵特调", DA14990000309, 3, 500}},
        {"14990000310", {u8"阿萨拉盾兵特调", DA14990000310, 3, 500}},
        {"14990000311", {u8"阿萨拉盾兵特调", DA14990000311, 3, 500}},
        {"14990000312", {u8"阿萨拉盾兵特调", DA14990000312, 3, 500}},
        {"14990000313", {u8"阿萨拉盾兵特调", DA14990000313, 3, 500}},
        {"14990000314", {u8"阿萨拉盾兵特调", DA14990000314, 3, 500}},
        {"14990000315", {u8"好戏开场", DA14990000315, 6, 1500}},
        {"14990000316", {u8"好戏开场", DA14990000316, 5, 1000}},
        {"14990000317", {u8"北境极光", DA14990000317, 4, 750}},
        {"14990000318", {u8"林间晨釉", DA14990000318, 4, 750}},
        {"14990000319", {u8"雪柠絮语", DA14990000319, 4, 750}},
        {"14990000320", {u8"绯色霞雾", DA14990000320, 4, 750}},
        {"14990000321", {u8"阿萨拉喷火兵特调", DA14990000321, 3, 500}},
        {"14990000322", {u8"阿萨拉喷火兵特调", DA14990000322, 3, 500}},
        {"14990000323", {u8"阿萨拉喷火兵特调", DA14990000323, 3, 500}},
        {"14990000324", {u8"阿萨拉喷火兵特调", DA14990000324, 3, 500}},
        {"14990000325", {u8"阿萨拉喷火兵特调", DA14990000325, 3, 500}},
        {"14990000326", {u8"阿萨拉喷火兵特调", DA14990000326, 3, 500}},
        {"14990000327", {u8"阿萨拉喷火兵特调", DA14990000327, 3, 500}},
        {"14990000328", {u8"阿萨拉喷火兵特调", DA14990000328, 3, 500}},
        {"14990000329", {u8"阿萨拉喷火兵特调", DA14990000329, 3, 500}},
        {"14990000330", {u8"阿萨拉喷火兵特调", DA14990000330, 3, 500}},
        {"14990000331", {u8"暮色四合", DA14990000331, 6, 1500}},
        {"14990000332", {u8"暮色四合", DA14990000332, 5, 1000}},
        {"14990000333", {u8"雪林星尘", DA14990000333, 4, 750}},
        {"14990000334", {u8"暮色熔金", DA14990000334, 4, 750}},
        {"14990000335", {u8"霜柠蜜露", DA14990000335, 4, 750}},
        {"14990000336", {u8"莓园霜蜜", DA14990000336, 4, 750}},
        {"14990000337", {u8"阿萨拉火箭兵特调", DA14990000337, 3, 500}},
        {"14990000338", {u8"阿萨拉火箭兵特调", DA14990000338, 3, 500}},
        {"14990000339", {u8"阿萨拉火箭兵特调", DA14990000339, 3, 500}},
        {"14990000340", {u8"阿萨拉火箭兵特调", DA14990000340, 3, 500}},
        {"14990000341", {u8"阿萨拉火箭兵特调", DA14990000341, 3, 500}},
        {"14990000342", {u8"阿萨拉火箭兵特调", DA14990000342, 3, 500}},
        {"14990000343", {u8"阿萨拉火箭兵特调", DA14990000343, 3, 500}},
        {"14990000344", {u8"阿萨拉火箭兵特调", DA14990000344, 3, 500}},
        {"14990000345", {u8"阿萨拉火箭兵特调", DA14990000345, 3, 500}},
        {"14990000346", {u8"阿萨拉火箭兵特调", DA14990000346, 3, 500}},
        {"14990000347", {u8"群星归位", DA14990000347, 6, 1500}},
        {"14990000348", {u8"群星归位", DA14990000348, 5, 1000}},
        {"14990000349", {u8"落日橙光", DA14990000349, 4, 750}},
        {"14990000350", {u8"薄荷橙屿", DA14990000350, 4, 750}},
        {"14990000351", {u8"烬光邮驿", DA14990000351, 4, 750}},
        {"14990000352", {u8"墨夜", DA14990000352, 4, 750}},
        {"14990000353", {u8"阿萨拉狙击兵特调", DA14990000353, 3, 500}},
        {"14990000354", {u8"阿萨拉狙击兵特调", DA14990000354, 3, 500}},
        {"14990000355", {u8"阿萨拉狙击兵特调", DA14990000355, 3, 500}},
        {"14990000356", {u8"阿萨拉狙击兵特调", DA14990000356, 3, 500}},
        {"14990000357", {u8"阿萨拉狙击兵特调", DA14990000357, 3, 500}},
        {"14990000358", {u8"阿萨拉狙击兵特调", DA14990000358, 3, 500}},
        {"14990000359", {u8"阿萨拉狙击兵特调", DA14990000359, 3, 500}},
        {"14990000360", {u8"阿萨拉狙击兵特调", DA14990000360, 3, 500}},
        {"14990000361", {u8"阿萨拉狙击兵特调", DA14990000361, 3, 500}},
        {"14990000362", {u8"阿萨拉狙击兵特调", DA14990000362, 3, 500}},
        {"14990000363", {u8"鳄鱼之泪", DA14990000363, 6, 1500}},
        {"14990000364", {u8"鳄鱼之泪", DA14990000364, 5, 1000}},
        {"14990000365", {u8"沉礁秘语", DA14990000365, 4, 750}},
        {"14990000366", {u8"绿浪私语", DA14990000366, 4, 750}},
        {"14990000367", {u8"淘金潮", DA14990000367, 4, 750}},
        {"14990000368", {u8"盗梦凉舟", DA14990000368, 4, 750}},
        {"14990000369", {u8"鳄鱼特调", DA14990000369, 3, 500}},
        {"14990000370", {u8"鳄鱼特调", DA14990000370, 3, 500}},
        {"14990000371", {u8"鳄鱼特调", DA14990000371, 3, 500}},
        {"14990000372", {u8"鳄鱼特调", DA14990000372, 3, 500}},
        {"14990000373", {u8"鳄鱼特调", DA14990000373, 3, 500}},
        {"14990000374", {u8"鳄鱼特调", DA14990000374, 3, 500}},
        {"14990000375", {u8"鳄鱼特调", DA14990000375, 3, 500}},
        {"14990000376", {u8"鳄鱼特调", DA14990000376, 3, 500}},
        {"14990000377", {u8"鳄鱼特调", DA14990000377, 3, 500}},
        {"14990000378", {u8"鳄鱼特调", DA14990000378, 3, 500}},
        {"14990000379", {u8"肘击狂欢", DA14990000379, 6, 1500}},
        {"14990000380", {u8"肘击狂欢", DA14990000380, 5, 1000}},
        {"14990000381", {u8"琥珀冬青", DA14990000381, 4, 750}},
        {"14990000382", {u8"琥珀晨霜", DA14990000382, 4, 750}},
        {"14990000383", {u8"瓷窑霁色", DA14990000383, 4, 750}},
        {"14990000384", {u8"古堡余晖", DA14990000384, 4, 750}},
        {"14990000385", {u8"雷斯特调", DA14990000385, 3, 500}},
        {"14990000386", {u8"雷斯特调", DA14990000386, 3, 500}},
        {"14990000387", {u8"雷斯特调", DA14990000387, 3, 500}},
        {"14990000388", {u8"雷斯特调", DA14990000388, 3, 500}},
        {"14990000389", {u8"雷斯特调", DA14990000389, 3, 500}},
        {"14990000390", {u8"雷斯特调", DA14990000390, 3, 500}},
        {"14990000391", {u8"雷斯特调", DA14990000391, 3, 500}},
        {"14990000392", {u8"雷斯特调", DA14990000392, 3, 500}},
        {"14990000393", {u8"雷斯特调", DA14990000393, 3, 500}},
        {"14990000394", {u8"雷斯特调", DA14990000394, 3, 500}},
        {"14990000395", {u8"赤枭之舞", DA14990000395, 6, 1500}},
        {"14990000396", {u8"赤枭之舞", DA14990000396, 5, 1000}},
        {"14990000397", {u8"青屿溯光", DA14990000397, 4, 750}},
        {"14990000398", {u8"青庭韶光", DA14990000398, 4, 750}},
        {"14990000399", {u8"剧场回声", DA14990000399, 4, 750}},
        {"14990000400", {u8"暮光情书", DA14990000400, 4, 750}},
        {"14990000401", {u8"塞伊德特调", DA14990000401, 3, 500}},
        {"14990000402", {u8"塞伊德特调", DA14990000402, 3, 500}},
        {"14990000403", {u8"塞伊德特调", DA14990000403, 3, 500}},
        {"14990000404", {u8"塞伊德特调", DA14990000404, 3, 500}},
        {"14990000405", {u8"塞伊德特调", DA14990000405, 3, 500}},
        {"14990000406", {u8"塞伊德特调", DA14990000406, 3, 500}},
        {"14990000407", {u8"塞伊德特调", DA14990000407, 3, 500}},
        {"14990000408", {u8"塞伊德特调", DA14990000408, 3, 500}},
        {"14990000409", {u8"塞伊德特调", DA14990000409, 3, 500}},
        {"14990000410", {u8"塞伊德特调", DA14990000410, 3, 500}},
        {"14990000414", {u8"玫语冰魄", DA14990000414, 4, 750}},
        {"14990000415", {u8"枣甜薄凉", DA14990000415, 4, 750}},
        {"14990000416", {u8"梅尔赫特调", DA14990000416, 3, 500}},
        {"14990000417", {u8"梅尔赫特调", DA14990000417, 3, 500}},
        {"14990000418", {u8"梅尔赫特调", DA14990000418, 3, 500}},
        {"14990000419", {u8"梅尔赫特调", DA14990000419, 3, 500}},
        {"14990000420", {u8"拂晓", DA14990000420, 6, 1500}},
        {"14990000421", {u8"拂晓", DA14990000421, 6, 1500}},
        {"14990000422", {u8"拂晓", DA14990000422, 5, 1000}},
        {"14990000423", {u8"椰风凉露", DA14990000423, 4, 750}},
        {"14990000424", {u8"柠苦之约", DA14990000424, 4, 750}},
        {"14990000425", {u8"梅尔赫特调", DA14990000425, 3, 500}},
        {"14990000426", {u8"梅尔赫特调", DA14990000426, 3, 500}},
        {"14990000427", {u8"梅尔赫特调", DA14990000427, 3, 500}},
        {"14990000428", {u8"梅尔赫特调", DA14990000428, 3, 500}},
        {"14990000429", {u8"苦旅", DA14990000429, 6, 1500}},
        {"14990000430", {u8"苦旅", DA14990000430, 6, 1500}},
        {"14990000431", {u8"苦旅", DA14990000431, 5, 1000}},
        {"14990000432", {u8"苦枣绝响", DA14990000432, 4, 750}},
        {"14990000433", {u8"椰苦沉金", DA14990000433, 4, 750}},
        {"14990000434", {u8"梅尔赫特调", DA14990000434, 3, 500}},
        {"14990000435", {u8"梅尔赫特调", DA14990000435, 3, 500}},
        {"14990000436", {u8"梅尔赫特调", DA14990000436, 3, 500}},
        {"14990000437", {u8"梅尔赫特调", DA14990000437, 3, 500}},
        {"14990000438", {u8"琥珀珠", DA14990000438, 6, 1500}},
        {"14990000439", {u8"琥珀珠", DA14990000439, 6, 1500}},
        {"14990000440", {u8"琥珀珠", DA14990000440, 5, 1000}},
        {"14990000441", {u8"柠椰伯爵", DA14990000441, 4, 750}},
        {"14990000442", {u8"玫椰絮语", DA14990000442, 4, 750}},
        {"14990000443", {u8"伯爵特调", DA14990000443, 3, 500}},
        {"14990000444", {u8"伯爵特调", DA14990000444, 3, 500}},
        {"14990000445", {u8"伯爵特调", DA14990000445, 3, 500}},
        {"14990000446", {u8"伯爵特调", DA14990000446, 3, 500}},
        {"14990000447", {u8"热带假期", DA14990000447, 6, 1500}},
        {"14990000448", {u8"热带假期", DA14990000448, 6, 1500}},
        {"14990000449", {u8"热带假期", DA14990000449, 5, 1000}},
        {"14990000450", {u8"枣玫流金", DA14990000450, 4, 750}},
        {"14990000451", {u8"柠枣和鸣", DA14990000451, 4, 750}},
        {"14990000452", {u8"伯爵特调", DA14990000452, 3, 500}},
        {"14990000453", {u8"伯爵特调", DA14990000453, 3, 500}},
        {"14990000454", {u8"伯爵特调", DA14990000454, 3, 500}},
        {"14990000455", {u8"伯爵特调", DA14990000455, 3, 500}},
        {"14990000456", {u8"霜脂", DA14990000456, 6, 1500}},
        {"14990000457", {u8"霜脂", DA14990000457, 6, 1500}},
        {"14990000458", {u8"霜脂", DA14990000458, 6, 1500}},
        {"14990000459", {u8"霜脂", DA14990000459, 5, 1000}},
        {"14990000460", {u8"苦椰沉爵", DA14990000460, 4, 750}},
        {"14990000461", {u8"枣风徐来", DA14990000461, 4, 750}},
        {"14990000462", {u8"伯爵特调", DA14990000462, 3, 500}},
        {"14990000463", {u8"伯爵特调", DA14990000463, 3, 500}},
        {"14990000464", {u8"伯爵特调", DA14990000464, 3, 500}},
        {"14990000465", {u8"伯爵特调", DA14990000465, 3, 500}},
        {"14990000466", {u8"阿萨拉花园", DA14990000466, 6, 1500}},
        {"14990000467", {u8"阿萨拉花园", DA14990000467, 6, 1500}},
        {"14990000468", {u8"阿萨拉花园", DA14990000468, 5, 1000}},
        {"14990000469", {u8"玫紫柠光", DA14990000469, 4, 750}},
        {"14990000470", {u8"紫薄柠语", DA14990000470, 4, 750}},
        {"14990000471", {u8"暮山紫特调", DA14990000471, 3, 500}},
        {"14990000472", {u8"暮山紫特调", DA14990000472, 3, 500}},
        {"14990000473", {u8"暮山紫特调", DA14990000473, 3, 500}},
        {"14990000474", {u8"暮山紫特调", DA14990000474, 3, 500}},
        {"14990000475", {u8"短途飞行", DA14990000475, 6, 1500}},
        {"14990000476", {u8"短途飞行", DA14990000476, 6, 1500}},
        {"14990000477", {u8"短途飞行", DA14990000477, 5, 1000}},
        {"14990000478", {u8"紫玫蜜语", DA14990000478, 4, 750}},
        {"14990000479", {u8"椰枣紫露", DA14990000479, 4, 750}},
        {"14990000480", {u8"暮山紫特调", DA14990000480, 3, 500}},
        {"14990000481", {u8"暮山紫特调", DA14990000481, 3, 500}},
        {"14990000482", {u8"暮山紫特调", DA14990000482, 3, 500}},
        {"14990000483", {u8"暮山紫特调", DA14990000483, 3, 500}},
        {"14990000484", {u8"女郎的面纱", DA14990000484, 6, 1500}},
        {"14990000485", {u8"女郎的面纱", DA14990000485, 6, 1500}},
        {"14990000486", {u8"女郎的面纱", DA14990000486, 5, 1000}},
        {"14990000487", {u8"玫椰紫梦", DA14990000487, 4, 750}},
        {"14990000488", {u8"紫柠苦韵", DA14990000488, 4, 750}},
        {"14990000489", {u8"暮山紫特调", DA14990000489, 3, 500}},
        {"14990000490", {u8"暮山紫特调", DA14990000490, 3, 500}},
        {"14990000491", {u8"暮山紫特调", DA14990000491, 3, 500}},
        {"14990000492", {u8"暮山紫特调", DA14990000492, 3, 500}},

        // 收集品与钥匙
        {"15010010001", {u8"洗衣粉", DA15010010001, 1, 1035}},
        {"15010010002", {u8"肥皂", DA15010010002, 1, 857}},
        {"15010010003", {u8"水杯", DA15010010003, 1, 1023}},
        {"15010010004", {u8"含氟牙膏", DA15010010004, 1, 2054}},
        {"15010010005", {u8"净澈洗发水", DA15010010005, 2, 3578}},
        {"15010010007", {u8"便捷抽纸", DA15010010007, 1, 868}},
        {"15010010008", {u8"火柴", DA15010010008, 1, 969}},
        {"15010010010", {u8"蚊香", DA15010010010, 1, 1054}},
        {"15010010011", {u8"洗洁精", DA15010010011, 1, 1254}},
        {"15010010012", {u8"花露水", DA15010010012, 2, 1871}},
        {"15010010013", {u8"电火机", DA15010010013, 2, 2208}},
        {"15010010014", {u8"不粘平底锅", DA15010010014, 2, 3560}},
        {"15010010015", {u8"迷你氢电池", DA15010010015, 2, 2322}},
        {"15010010017", {u8"洁厕剂", DA15010010017, 1, 2384}},
        {"15010010018", {u8"阿甘油", DA15010010018, 2, 2208}},
        {"15010040001", {u8"剃须刀", DA15010040001, 2, 3648}},
        {"15010040003", {u8"电水壶", DA15010040003, 1, 889}},
        {"15010040004", {u8"电动牙刷", DA15010040004, 2, 3892}},
        {"15010040005", {u8"电吹风", DA15010040005, 2, 3318}},
        {"15010050001", {u8"黄金瞪羚", DA15010050001, 6, 455560}},
        {"15020010001", {u8"精密工具组", DA15020010001, 1, 1031}},
        {"15020010002", {u8"防水胶布", DA15020010002, 1, 1022}},
        {"15020010003", {u8"布基胶带", DA15020010003, 1, 1156}},
        {"15020010004", {u8"油漆刷", DA15020010004, 1, 1238}},
        {"15020010005", {u8"螺丝刀", DA15020010005, 2, 2381}},
        {"15020010006", {u8"工具刀", DA15020010006, 1, 2183}},
        {"15020010007", {u8"电动爆破锤", DA15020010007, 2, 3498}},
        {"15020010008", {u8"原木木板", DA15020010008, 2, 3500}},
        {"15020010010", {u8"音波测距卷尺", DA15020010010, 1, 974}},
        {"15020010012", {u8"电线", DA15020010012, 2, 2062}},
        {"15020010014", {u8"直角尺", DA15020010014, 1, 2465}},
        {"15020010015", {u8"一包水泥", DA15020010015, 3, 39217}},
        {"15020010016", {u8"一桶油漆", DA15020010016, 3, 21894}},
        {"15020010017", {u8"便携液压扳手", DA15020010017, 2, 2048}},
        {"15020010018", {u8"机械破障锤", DA15020010018, 3, 20090}},
        {"15020010019", {u8"尖嘴钳", DA15020010019, 2, 2152}},
        {"15020010020", {u8"电笔", DA15020010020, 2, 2256}},
        {"15020010021", {u8"角磨机", DA15020010021, 2, 3391}},
        {"15020010023", {u8"高精数显卡尺", DA15020010023, 3, 11248}},
        {"15020010024", {u8"高出力粉碎钳", DA15020010024, 4, 33223}},
        {"15020010025", {u8"高分子布料", DA15020010025, 3, 16369}},
        {"15020010026", {u8"波纹软管", DA15020010026, 2, 2058}},
        {"15020010027", {u8"模拟温度计", DA15020010027, 2, 2184}},
        {"15020010028", {u8"燃油", DA15020010028, 3, 22975}},
        {"15020010030", {u8"喷漆", DA15020010030, 2, 3244}},
        {"15020010031", {u8"强化碳纤维板", DA15020010031, 6, 2156486}},
        {"15020010032", {u8"LED灯管", DA15020010032, 2, 2769}},
        {"15020010033", {u8"火箭燃料", DA15020010033, 6, 1498562}},
        {"15020010034", {u8"低级燃料", DA15020010034, 3, 9912}},
        {"15020010035", {u8"高级燃料", DA15020010035, 4, 29204}},
        {"15020010036", {u8"燃料电池", DA15020010036, 5, 389546}},
        {"15020010037", {u8"燃气罐", DA15020010037, 3, 22200}},
        {"15020040001", {u8"工具箱", DA15020040001, 3, 25614}},
        {"15020040002", {u8"芳纶纤维", DA15020040002, 3, 16945}},
        {"15020040003", {u8"压力计", DA15020040003, 2, 3584}},
        {"15020040004", {u8"水平仪", DA15020040004, 2, 3681}},
        {"15020050001", {u8"自旋型手锯", DA15020050001, 4, 58648}},
        {"15020050002", {u8"无线便携电钻", DA15020050002, 3, 22535}},
        {"15020050003", {u8"聚乙烯纤维", DA15020050003, 4, 14607}},
        {"15020050004", {u8"防弹陶瓷", DA15020050004, 4, 36603}},
        {"15020050005", {u8"特种钢", DA15020050005, 4, 11487}},
        {"15020050006", {u8"钛合金", DA15020050006, 4, 24073}},
        {"15020050007", {u8"电容", DA15020050007, 2, 2399}},
        {"15020050008", {u8"继电器", DA15020050008, 3, 8511}},
        {"15030010001", {u8"军用移动电源", DA15030010001, 3, 9016}},
        {"15030010002", {u8"手机电池", DA15030010002, 2, 2062}},
        {"15030010003", {u8"手环", DA15030010003, 2, 2335}},
        {"15030010005", {u8"游戏卡带", DA15030010005, 3, 10108}},
        {"15030010006", {u8"红白机手柄", DA15030010006, 3, 9566}},
        {"15030010007", {u8"DVD光驱", DA15030010007, 2, 3351}},
        {"15030010008", {u8"音频播放器", DA15030010008, 3, 7923}},
        {"15030010009", {u8"鼠标", DA15030010009, 1, 877}},
        {"15030010011", {u8"电源", DA15030010011, 2, 4991}},
        {"15030010012", {u8"摄影机", DA15030010012, 6, 652598}},
        {"15030010013", {u8"印刷电路板", DA15030010013, 2, 2156}},
        {"15030010014", {u8"键盘", DA15030010014, 2, 2539}},
        {"15030010015", {u8"蓝牙耳机", DA15030010015, 2, 2206}},
        {"15030010018", {u8"风冷散热器", DA15030010018, 2, 2471}},
        {"15030010019", {u8"机械硬盘", DA15030010019, 2, 2332}},
        {"15030010020", {u8"喇叭零件", DA15030010020, 1, 1200}},
        {"15030040001", {u8"镜头", DA15030040001, 5, 107041}},
        {"15030040002", {u8"摄像头", DA15030040002, 3, 8848}},
        {"15030040003", {u8"CPU", DA15030040003, 5, 68146}},
        {"15030040004", {u8"水冷散热器", DA15030040004, 2, 4352}},
        {"15030040005", {u8"固态硬盘", DA15030040005, 4, 45648}},
        {"15030040006", {u8"内存条", DA15030040006, 4, 35456}},
        {"15030040007", {u8"ASOS电脑主板", DA15030040007, 4, 50656}},
        {"15030040008", {u8"Obox游戏手柄", DA15030040008, 3, 7923}},
        {"15030040009", {u8"调制解调器", DA15030040009, 2, 2153}},
        {"15030040010", {u8"液晶显示屏", DA15030040010, 3, 19554}},
        {"15030040011", {u8"超高频读卡器", DA15030040011, 2, 2437}},
        {"15030040012", {u8"收音机", DA15030040012, 4, 32560}},
        {"15030040013", {u8"手机", DA15030040013, 5, 65064}},
        {"15030040014", {u8"电子干扰器", DA15030040014, 4, 16285}},
        {"15030050001", {u8"显卡", DA15030050001, 6, 352858}},
        {"15030050002", {u8"军用无人机", DA15030050002, 6, 551235}},
        {"15030050003", {u8"可编程处理器", DA15030050003, 5, 72219}},
        {"15030050004", {u8"军用电台", DA15030050004, 6, 759856}},
        {"15030050005", {u8"HIFI声卡", DA15030050005, 4, 33900}},
        {"15030050006", {u8"数码相机", DA15030050006, 5, 74682}},
        {"15030050007", {u8"笔记本电脑", DA15030050007, 6, 1115461}},
        {"15030050008", {u8"刀片服务器", DA15030050008, 6, 1516045}},
        {"15030050010", {u8"GS5 主机", DA15030050010, 6, 813407}},
        {"15030050011", {u8"GS5 手柄", DA15030050011, 4, 38684}},
        {"15030050012", {u8"高速磁盘阵列", DA15030050012, 6, 1559329}},
        {"15030050013", {u8"G.T.I卫星通信天线", DA15030050013, 6, 471504}},
        {"15030050014", {u8"飞行记录仪", DA15030050014, 6, 1456215}},
        {"15030050015", {u8"相控阵雷达", DA15030050015, 6, 1770215}},
        {"15030050016", {u8"太阳能板", DA15030050016, 3, 25920}},
        {"15030050017", {u8"军用炮弹", DA15030050017, 6, 1535984}},
        {"15030050018", {u8"军用控制终端", DA15030050018, 6, 409050}},
        {"15030050019", {u8"军用炸药", DA15030050019, 5, 135122}},
        {"15040010002", {u8"多功能数据线", DA15040010002, 1, 1150}},
        {"15040010003", {u8"古老的斯芬克斯像", DA15040010003, 2, 4398}},
        {"15040010004", {u8"麻将-幺鸡", DA15040010004, 1, 855}},
        {"15040010005", {u8"麻将-五饼", DA15040010005, 1, 897}},
        {"15040010006", {u8"麻将-八万", DA15040010006, 1, 761}},
        {"15040010007", {u8"扑克牌-J", DA15040010007, 1, 912}},
        {"15040010008", {u8"扑克牌-Q", DA15040010008, 1, 912}},
        {"15040010009", {u8"扑克牌-K", DA15040010009, 1, 913}},
        {"15040010010", {u8"谷鲜猫粮", DA15040010010, 2, 3410}},
        {"15040010011", {u8"清洁猫砂", DA15040010011, 2, 2277}},
        {"15040010012", {u8"插座", DA15040010012, 2, 2068}},
        {"15040010013", {u8"微积分读本", DA15040010013, 1, 1384}},
        {"15040010014", {u8"阿萨拉风情水壶", DA15040010014, 4, 43412}},
        {"15040010015", {u8"间谍笔", DA15040010015, 4, 28456}},
        {"15040010016", {u8"网线", DA15040010016, 1, 1012}},
        {"15040010017", {u8"火药", DA15040010017, 3, 14085}},
        {"15040010018", {u8"天线", DA15040010018, 2, 3701}},
        {"15040010019", {u8"E型滤毒罐", DA15040010019, 5, 59271}},
        {"15040010020", {u8"打印纸", DA15040010020, 2, 3340}},
        {"15040010021", {u8"枪械零件", DA15040010021, 3, 13069}},
        {"15040010022", {u8"转换插座", DA15040010022, 3, 9697}},
        {"15040010023", {u8"移动电缆", DA15040010023, 5, 53991}},
        {"15040040006", {u8"刹车盘", DA15040040006, 2, 6846}},
        {"15040040007", {u8"电动车电池", DA15040040007, 4, 90083}},
        {"15040050002", {u8"克劳迪乌斯半身像", DA15040050002, 6, 1326548}},
        {"15040050003", {u8"已损坏的热像仪", DA15040050003, 4, 63629}},
        {"15050100001", {u8"水泥厂办公室", DA零号大坝白卡, 4, 334659}},
        {"15050100002", {u8"水泥厂宿舍102", DA15050100002, 3, 200}},
        {"15050100003", {u8"水泥厂宿舍201", DA零号大坝白卡, 4, 401119}},
        {"15050100004", {u8"军营保管室", DA零号大坝白卡, 4, 488646}},
        {"15050100005", {u8"中心储藏室", DA15050100005, 3, 200}},
        {"15050100006", {u8"售票办公室", DA零号大坝白卡, 4, 501037}},
        {"15050100007", {u8"中心贵宾室", DA零号大坝白卡, 4, 357350}},
        {"15050100008", {u8"变电站技术室", DA零号大坝白卡, 6, 1728867}},
        {"15050100009", {u8"变电站宿舍", DA零号大坝白卡, 3, 42000}},
        {"15050100010", {u8"西楼储物间", DA15050100010, 3, 200}},
        {"15050100011", {u8"西楼医务室", DA零号大坝白卡, 3, 147000}},
        {"15050100012", {u8"西楼武器室", DA15050100012, 4, 200}},
        {"15050100013", {u8"西楼调控房", DA零号大坝白卡, 5, 903166}},
        {"15050100014", {u8"西楼监视室", DA零号大坝白卡, 5, 563424}},
        {"15050100015", {u8"东楼档案室", DA15050100015, 3, 200}},
        {"15050100016", {u8"设备领用室", DA零号大坝白卡, 5, 467090}},
        {"15050100017", {u8"HA570072号集装箱(long1)", DA15050100017, 5, 0}},
        {"15050100018", {u8"东楼202办公室", DA15050100018, 3, 200}},
        {"15050100019", {u8"东楼经理室", DA零号大坝金卡, 6, 2258067}},
        {"15050100020", {u8"变电站技术室", DA15050100020, 3, 200}},
        {"15050100021", {u8"东楼杂货间", DA15050100021, 3, 94500}},
        {"15050100022", {u8"地下通道钥匙", DA零号大坝白卡, 4, 250000}},
        {"15050100055", {u8"零号大坝-隐秘钥匙", DA15050100055, 5, 200}},
        {"15050100056", {u8"零号大坝-隐秘钥匙1", DA15050100056, 5, 200}},
        {"15050100057", {u8"零号大坝-隐秘钥匙2", DA15050100057, 5, 200}},
        {"15050101001", {u8"(仿制)水泥厂办公室", DA15050101001, 4, 66931}},
        {"15050101002", {u8"(仿制)水泥厂宿舍102", DA15050101002, 3, 200}},
        {"15050101003", {u8"(仿制)水泥厂宿舍201", DA15050101003, 4, 80223}},
        {"15050101004", {u8"(仿制)军营保管室", DA15050101004, 4, 97729}},
        {"15050101005", {u8"(仿制)中心储藏室", DA15050101005, 3, 200}},
        {"15050101006", {u8"(仿制)售票办公室", DA15050101006, 4, 100207}},
        {"15050101007", {u8"(仿制)中心贵宾室", DA15050101007, 4, 71470}},
        {"15050101008", {u8"(仿制)变电站技术室", DA15050101008, 6, 345773}},
        {"15050101009", {u8"(仿制)变电站宿舍", DA15050101009, 3, 15750}},
        {"15050101010", {u8"(仿制)西楼储物间", DA15050101010, 3, 200}},
        {"15050101011", {u8"(仿制)西楼医务室", DA15050101011, 3, 46021}},
        {"15050101012", {u8"(仿制)西楼武器室", DA15050101012, 4, 200}},
        {"15050101013", {u8"(仿制)西楼调控房", DA15050101013, 5, 180633}},
        {"15050101014", {u8"(仿制)西楼监视室", DA15050101014, 5, 112684}},
        {"15050101015", {u8"(仿制)东楼档案室", DA15050101015, 3, 200}},
        {"15050101016", {u8"(仿制)设备领用室", DA15050101016, 5, 93417}},
        {"15050101017", {u8"(仿制)HA570072号集装箱(long1)", DA15050101017, 5, 0}},
        {"15050101018", {u8"(仿制)东楼202办公室", DA15050101018, 3, 200}},
        {"15050101019", {u8"(仿制)东楼经理室", DA15050101019, 6, 451613}},
        {"15050101020", {u8"(仿制)变电站技术室", DA15050101020, 3, 200}},
        {"15050101021", {u8"(仿制)东楼杂货间（机制）", DA15050101021, 3, 15000}},
        {"15050101022", {u8"(仿制)地下通道钥匙", DA15050101022, 4, 50000}},
        {"15050200001", {u8"总裁室会客厅", DA航天基地金卡, 6, 3749050}},
        {"15050200002", {u8"东区吊桥", DA航天基地白卡, 5, 2120000}},
        {"15050200003", {u8"蓝室数据中心", DA航天基地白卡, 5, 1165521}},
        {"15050200004", {u8"黑室服务器室", DA航天基地白卡, 6, 2091300}},
        {"15050200005", {u8"蓝室核心", DA航天基地白卡, 6, 2040774}},
        {"15050200006", {u8"浮力室医务间", DA航天基地白卡, 4, 357094}},
        {"15050200007", {u8"西区大门", DA航天基地白卡, 4, 800000}},
        {"15050200008", {u8"中控室三楼", DA航天基地白卡, 4, 581835}},
        {"15050200009", {u8"员工通道", DA航天基地白卡, 4, 740000}},
        {"15050200010", {u8"组装车间二楼实验室", DA航天基地白卡, 4, 868277}},
        {"15050200011", {u8"蓝室玻璃房", DA航天基地白卡, 4, 1227945}},
        {"15050200012", {u8"3号宿舍里屋", DA航天基地白卡, 4, 688823}},
        {"15050200013", {u8"总裁室放映厅", DA15050200013, 6, 2310000}},
        {"15050200014", {u8"完好的A级工卡", DA15050200014, 5, 29979}},
        {"15050201001", {u8"(仿制)总裁室会客厅", DA15050201001, 6, 374905}},
        {"15050201002", {u8"(仿制)东区吊桥", DA15050201002, 5, 212000}},
        {"15050201003", {u8"(仿制)蓝室数据中心", DA15050201003, 5, 116552}},
        {"15050201004", {u8"(仿制)黑室服务器室", DA15050201004, 6, 209129}},
        {"15050201005", {u8"(仿制)蓝室核心", DA15050201005, 6, 204077}},
        {"15050201006", {u8"(仿制)浮力室医务间", DA15050201006, 4, 35709}},
        {"15050201007", {u8"(仿制)西区大门", DA15050201007, 4, 80000}},
        {"15050201008", {u8"(仿制)中控室三楼", DA15050201008, 4, 58183}},
        {"15050201009", {u8"(仿制)员工通道", DA15050201009, 4, 74000}},
        {"15050201010", {u8"(仿制)组装车间二楼实验室", DA15050201010, 4, 86827}},
        {"15050201011", {u8"(仿制)蓝室玻璃房", DA15050201011, 4, 122794}},
        {"15050201012", {u8"(仿制)3号宿舍里屋", DA15050201012, 4, 68882}},
        {"15050201013", {u8"(仿制)总裁室放映厅", DA15050201013, 6, 210000}},
        {"15050300001", {u8"酒店国王房", DA长弓溪谷金卡, 6, 2363076}},
        {"15050300002", {u8"储藏站密室", DA15050300002, 1, 200}},
        {"15050300003", {u8"酒店王后房", DA15050300003, 1, 200}},
        {"15050300004", {u8"酒店护卫房", DA15050300004, 1, 200}},
        {"15050300005", {u8"酒店王子房", DA长弓溪谷白卡, 5, 1075773}},
        {"15050300006", {u8"酒店公主房", DA15050300006, 1, 200}},
        {"15050300007", {u8"酒店士兵房", DA15050300007, 1, 200}},
        {"15050300008", {u8"酒店黑桃房", DA长弓溪谷白卡, 5, 839468}},
        {"15050300009", {u8"酒店红桃房", DA15050300009, 1, 200}},
        {"15050300010", {u8"酒店梅花房", DA15050300010, 1, 200}},
        {"15050300011", {u8"酒店方片房", DA长弓溪谷白卡, 5, 676819}},
        {"15050300012", {u8"酒店泳池更衣室", DA15050300012, 1, 200}},
        {"15050300013", {u8"雷达站无人机平台", DA长弓溪谷金卡, 6, 1964029}},
        {"15050300014", {u8"雷达站控制室", DA长弓溪谷白卡, 5, 776703}},
        {"15050300015", {u8"雷达站数据中心", DA长弓溪谷白卡, 5, 941173}},
        {"15050300016", {u8"雷达站指挥后台", DA15050300016, 1, 200}},
        {"15050300017", {u8"雷达站会议室", DA长弓溪谷白卡, 4, 491353}},
        {"15050300018", {u8"雷达站机房", DA15050300018, 5, 200}},
        {"15050300019", {u8"实验楼资料室", DA长弓溪谷白卡, 5, 847528}},
        {"15050300020", {u8"实验楼办公室", DA长弓溪谷白卡, 5, 772987}},
        {"15050300021", {u8"雷达侧门钥匙", DA长弓溪谷白卡, 3, 200000}},
        {"15050300023", {u8"综合楼休息室", DA15050300023, 1, 200}},
        {"15050300024", {u8"雷达站仓库", DA15050300024, 1, 200}},
        {"15050300025", {u8"运输机会议室", DA长弓溪谷白卡, 4, 512665}},
        {"15050300026", {u8"小镇餐厅", DA长弓溪谷白卡, 4, 555841}},
        {"15050300027", {u8"码头看守房", DA15050300027, 1, 200}},
        {"15050300028", {u8"超星车站控制室", DA15050300028, 3, 200}},
        {"15050300029", {u8"检查站库房", DA长弓溪谷白卡, 3, 252000}},
        {"15050300030", {u8"破旧村庄小屋", DA15050300030, 1, 200}},
        {"15050300031", {u8"牧场管理房", DA长弓溪谷白卡, 3, 42000}},
        {"15050300032", {u8"酒店将军房", DA长弓溪谷白卡, 5, 755096}},
        {"15050300033", {u8"铁脊车站售票室", DA长弓溪谷白卡, 3, 42000}},
        {"15050300034", {u8"长弓溪谷-隐秘钥匙", DA15050300034, 3, 200}},
        {"15050300035", {u8"长弓溪谷-隐秘钥匙1", DA15050300035, 3, 200}},
        {"15050300036", {u8"长弓溪谷-隐秘钥匙2", DA15050300036, 3, 200}},
        {"15050301001", {u8"(仿制)酒店国王房", DA15050301001, 6, 472615}},
        {"15050301002", {u8"(仿制)储藏站密室", DA15050301002, 1, 200}},
        {"15050301003", {u8"(仿制)酒店王后房", DA15050301003, 1, 200}},
        {"15050301004", {u8"(仿制)酒店护卫房", DA15050301004, 1, 200}},
        {"15050301005", {u8"(仿制)酒店王子房", DA15050301005, 5, 215154}},
        {"15050301006", {u8"(仿制)酒店公主房", DA15050301006, 1, 200}},
        {"15050301007", {u8"(仿制)酒店士兵房", DA15050301007, 1, 200}},
        {"15050301008", {u8"(仿制)酒店黑桃房", DA15050301008, 5, 167893}},
        {"15050301009", {u8"(仿制)酒店红桃房", DA15050301009, 1, 200}},
        {"15050301010", {u8"(仿制)酒店梅花房", DA15050301010, 1, 200}},
        {"15050301011", {u8"(仿制)酒店方片房", DA15050301011, 5, 135363}},
        {"15050301012", {u8"(仿制)酒店泳池更衣室", DA15050301012, 1, 200}},
        {"15050301013", {u8"(仿制)雷达站无人机平台", DA15050301013, 6, 392805}},
        {"15050301014", {u8"(仿制)雷达站控制室", DA15050301014, 5, 155340}},
        {"15050301015", {u8"(仿制)雷达站数据中心", DA15050301015, 5, 188234}},
        {"15050301016", {u8"(仿制)雷达站指挥后台", DA15050301016, 1, 200}},
        {"15050301017", {u8"(仿制)雷达站会议室", DA15050301017, 4, 98270}},
        {"15050301018", {u8"(仿制)雷达站机房", DA15050301018, 5, 200}},
        {"15050301019", {u8"(仿制)实验楼资料室", DA15050301019, 5, 169505}},
        {"15050301020", {u8"(仿制)实验楼办公室", DA15050301020, 5, 154597}},
        {"15050301021", {u8"(仿制)雷达侧门钥匙", DA15050301021, 3, 40000}},
        {"15050301023", {u8"(仿制)综合楼休息室", DA15050301023, 1, 200}},
        {"15050301024", {u8"(仿制)雷达站仓库", DA15050301024, 1, 200}},
        {"15050301025", {u8"(仿制)运输机会议室", DA15050301025, 4, 102532}},
        {"15050301026", {u8"(仿制)小镇餐厅", DA15050301026, 4, 111168}},
        {"15050301027", {u8"(仿制)码头看守房", DA15050301027, 1, 200}},
        {"15050301028", {u8"(仿制)超星车站控制室", DA15050301028, 3, 200}},
        {"15050301029", {u8"(仿制)检查站库房", DA15050301029, 3, 89500}},
        {"15050301030", {u8"(仿制)破旧村庄小屋", DA15050301030, 1, 200}},
        {"15050301031", {u8"(仿制)牧场管理房", DA15050301031, 3, 50143}},
        {"15050301032", {u8"(仿制)酒店将军房", DA15050301032, 5, 151019}},
        {"15050301033", {u8"(仿制)铁脊车站售票室", DA15050301033, 3, 67998}},
        {"15050400001", {u8"地下金库储藏间", DA巴克什金卡, 6, 1866365}},
        {"15050400002", {u8"博物馆展厅套间", DA巴克什白卡, 6, 976833}},
        {"15050400003", {u8"博物馆废弃展厅", DA巴克什白卡, 5, 852975}},
        {"15050400004", {u8"博物馆监控室", DA巴克什白卡, 5, 352154}},
        {"15050400005", {u8"老浴场贵宾室", DA巴克什白卡, 6, 976684}},
        {"15050400006", {u8"旅店用餐间", DA巴克什白卡, 6, 1235119}},
        {"15050400007", {u8"旅店员工休息室", DA巴克什白卡, 4, 352394}},
        {"15050400008", {u8"西城民宅卧室", DA巴克什白卡, 4, 244606}},
        {"15050400009", {u8"东城民宅卧室", DA巴克什白卡, 4, 348233}},
        {"15050400010", {u8"老浴场餐厅", DA巴克什白卡, 4, 459088}},
        {"15050400011", {u8"1号审讯室", DA巴克什白卡, 5, 735673}},
        {"15050400012", {u8"海洋监测厅", DA巴克什白卡, 4, 617012}},
        {"15050400013", {u8"总裁会议室", DA巴克什白卡, 6, 1774520}},
        {"15050400014", {u8"巴别塔供电权限卡", DA巴克什白卡, 5, 320000}},
        {"15050400015", {u8"生物数据机房", DA巴克什白卡, 5, 639240}},
        {"15050400016", {u8"Relink植入手术室", DA巴克什白卡, 5, 1032977}},
        {"15050400017", {u8"医疗会议室", DA巴克什白卡, 5, 912675}},
        {"15050400018", {u8"门诊室", DA巴克什白卡, 5, 413339}},
        {"15050401001", {u8"(仿制)地下金库储藏间", DA15050401001, 6, 186636}},
        {"15050401002", {u8"(仿制)博物馆展厅套间", DA15050401002, 6, 195366}},
        {"15050401004", {u8"(仿制)博物馆监控室", DA15050401004, 5, 70430}},
        {"15050401005", {u8"(仿制)老浴场贵宾室", DA15050401005, 6, 195336}},
        {"15050401006", {u8"(仿制)旅店用餐间", DA15050401006, 6, 247023}},
        {"15050401007", {u8"(仿制)旅店员工休息室", DA15050401007, 4, 70478}},
        {"15050401008", {u8"(仿制)西城民宅卧室", DA15050401008, 4, 48921}},
        {"15050401009", {u8"(仿制)东城民宅卧室", DA15050401009, 4, 69646}},
        {"15050401010", {u8"(仿制)老浴场餐厅", DA15050401010, 4, 91817}},
        {"15050401011", {u8"(仿制)1号审讯室", DA15050401011, 5, 147134}},
        {"15050401012", {u8"(仿制)海洋监测厅", DA15050401012, 4, 123402}},
        {"15050401013", {u8"(仿制)总裁会议室", DA15050401013, 6, 177452}},
        {"15050401014", {u8"(仿制)巴别塔供电权限卡", DA15050401014, 5, 64000}},
        {"15050401015", {u8"(仿制)生物数据机房", DA15050401015, 5, 127847}},
        {"15050401016", {u8"(仿制)Relink植入手术室", DA15050401016, 5, 206595}},
        {"15050401017", {u8"(仿制)医疗会议室", DA15050401017, 5, 182535}},
        {"15050401018", {u8"(仿制)门诊室", DA15050401018, 5, 82667}},
        {"15050500001", {u8"监狱审讯室", DA15050500001, 5, 1857276}},
        {"15050500002", {u8"生物样本室", DA15050500002, 6, 2575696}},
        {"15050500003", {u8"监狱体检室", DA15050500003, 4, 762402}},
        {"15050500004", {u8"典狱长收藏室", DA15050500004, 6, 2934984}},
        {"15050500005", {u8"人偶影印室", DA15050500005, 5, 1467914}},
        {"15050500006", {u8"顶层办公间", DA15050500006, 4, 767691}},
        {"15050500007", {u8"仓库区监控房", DA15050500007, 4, 792215}},
        {"15050500008", {u8"监狱服务器房", DA15050500008, 4, 905746}},
        {"15050500009", {u8"食堂洗碗间", DA15050500009, 4, 1400735}},
        {"15050500010", {u8"水位控制室", DA15050500010, 5, 1365434}},
        {"15050500011", {u8"一级监狱权限卡", DA15050500011, 4, 985104}},
        {"15050500012", {u8"二级监狱权限卡", DA15050500012, 5, 1654005}},
        {"15050500013", {u8"三级监狱权限卡", DA15050500013, 6, 2734271}},
        {"15050500014", {u8"格赫罗斯审判卡", DA15050500014, 0, 66666}},
        {"15050501001", {u8"(仿制)监狱审讯室", DA15050501001, 5, 185727}},
        {"15050501002", {u8"(仿制)生物样本室", DA15050501002, 6, 257569}},
        {"15050501003", {u8"(仿制)监狱体检室", DA15050501003, 4, 76240}},
        {"15050501004", {u8"(仿制)典狱长收藏室", DA15050501004, 6, 293498}},
        {"15050501005", {u8"(仿制)人偶影印室", DA15050501005, 5, 146791}},
        {"15050501006", {u8"(仿制)顶层办公间", DA15050501006, 4, 76769}},
        {"15050501007", {u8"(仿制)仓库区监控房", DA15050501007, 4, 79221}},
        {"15050501008", {u8"(仿制)监狱服务器房", DA15050501008, 4, 90574}},
        {"15050501009", {u8"(仿制)食堂洗碗间", DA15050501009, 4, 140073}},
        {"15050501010", {u8"(仿制)水位控制室", DA15050501010, 5, 136543}},
        {"15050501011", {u8"(仿制)一级监狱权限卡", DA15050501011, 4, 39404}},
        {"15050501012", {u8"(仿制)二级监狱权限卡", DA15050501012, 5, 66160}},
        {"15050501013", {u8"(仿制)三级监狱权限卡", DA15050501013, 6, 136713}},
        {"15050501014", {u8"(仿制)格赫罗斯审判卡", DA15050501014, 0, 66666}},
        {"15050600001", {u8"托卡马克数据中心", DA15050600001, 4, 982010}},
        {"15050600002", {u8"乏燃料厂机房", DA15050600002, 5, 1061770}},
        {"15050600003", {u8"反应堆总控核心", DA15050600003, 6, 3968980}},
        {"15050600004", {u8"汽轮机控制室", DA15050600004, 5, 1139180}},
        {"15050600005", {u8"压水堆服务器室", DA15050600005, 4, 1021310}},
        {"15050600006", {u8"仿星器控制室", DA15050600006, 4, 891020}},
        {"15050600007", {u8"铁路通道", DA15050600007, 4, 500000}},
        {"15050601001", {u8"(仿制)托卡马克数据中心", DA15050601001, 4, 196402}},
        {"15050601002", {u8"(仿制)乏燃料厂机房", DA15050601002, 5, 212354}},
        {"15050601003", {u8"(仿制)反应堆总控核心", DA15050601003, 6, 396898}},
        {"15050601004", {u8"(仿制)汽轮机控制室", DA15050601004, 5, 227836}},
        {"15050601005", {u8"(仿制)压水堆服务器室", DA15050601005, 4, 204262}},
        {"15050601006", {u8"(仿制)仿星器控制室", DA15050601006, 4, 178204}},
        {"15050601007", {u8"(仿制)铁路通道", DA15050601007, 4, 100000}},
        {"15050700001", {u8"车队钥匙", DA15050700001, 6, 1}},
        {"15050901001", {u8"???#L1-3", NULL, 5, 6000}},
        {"15050901002", {u8"???#L2-3", NULL, 5, 6000}},
        {"15050901003", {u8"???#L3-3", NULL, 5, 6000}},
        {"15050901004", {u8"???#L0-0", NULL, 5, 6000}},
        {"15050901006", {u8"???#D1-3", NULL, 5, 6000}},
        {"15050901007", {u8"???#D2-3", NULL, 5, 6000}},
        {"15050901008", {u8"???#D3-3", NULL, 5, 6000}},
        {"15050951001", {u8"大卫房间钥匙", DA15050951001, 5, 1765}},
        {"15059900001", {u8"万能钥匙", NULL, 6, 200000}},
        {"15059900002", {u8"赛伊德黑卡", DA15059900002, 6, 50000}},
        {"15059900003", {u8"雷斯黑卡", DA15059900003, 6, 50000}},
        {"15059900004", {u8"巴克什万能钥匙", NULL, 6, 20000}},
        {"15059900005", {u8"航天基地万能钥匙", NULL, 6, 20000}},
        {"15059900006", {u8"潮汐监狱万能钥匙", NULL, 6, 20000}},
        {"15059900007", {u8"(烽火挑战)零号大坝万能钥匙", DA15059900007, 6, 100}},
        {"15059900008", {u8"(烽火挑战)巴克什万能钥匙", DA15059900008, 6, 100}},
        {"15059900009", {u8"(烽火挑战)航天基地万能钥匙", DA15059900009, 6, 100}},
        {"15059900010", {u8"(烽火挑战)潮汐监狱万能钥匙", DA15059900010, 6, 1}},
        {"15059900011", {u8"(巅峰赛)航天基地万能钥匙", DA15059900011, 6, 1}},
        {"15059900012", {u8"H1000黑卡", DA15059900012, 6, 50000}},
        {"15059900013", {u8"(巅峰赛)航天基地万能钥匙", DA15059900013, 6, 1}},
        {"15059900014", {u8"AZ-3万能钥匙", DA15059900014, 6, 1}},
        {"15059901001", {u8"(仿制)万能钥匙", DA15059901001, 6, 200000}},
        {"15059901002", {u8"(仿制)零号大坝万能钥匙", DA15059901002, 6, 200000}},
        {"15059901003", {u8"(仿制)长弓溪谷万能钥匙", DA15059901003, 6, 200000}},
        {"15059901004", {u8"(仿制)巴克什万能钥匙", DA15059901004, 6, 200000}},
        {"15059901005", {u8"(仿制)航天基地万能钥匙", DA15059901005, 6, 200000}},
        {"15059901006", {u8"(仿制)潮汐监狱万能钥匙", DA15059901006, 6, 200000}},
        {"15059901007", {u8"(仿制)AZ-3万能钥匙", DA15059901007, 6, 200000}},
        {"15059990002", {u8"塞伊德黑卡", NULL, 6, 20000}},
        {"15059990003", {u8"雷斯黑卡", NULL, 6, 20000}},
        {"15060010001", {u8"盐溶液", DA15060010001, 2, 2048}},
        {"15060010002", {u8"手术镊子", DA15060010002, 2, 2118}},
        {"15060010003", {u8"小药瓶", DA15060010003, 2, 2252}},
        {"15060010004", {u8"额温枪", DA15060010004, 3, 8241}},
        {"15060010005", {u8"体温计", DA15060010005, 1, 653}},
        {"15060010006", {u8"听诊器", DA15060010006, 3, 11866}},
        {"15060010007", {u8"医用酒精", DA15060010007, 3, 9128}},
        {"15060010008", {u8"手术剪刀", DA15060010008, 1, 912}},
        {"15060010009", {u8"外科手套", DA15060010009, 1, 1065}},
        {"15060010010", {u8"注射器", DA15060010010, 2, 2249}},
        {"15060010011", {u8"口罩", DA15060010011, 1, 930}},
        {"15060010012", {u8"输液工具", DA15060010012, 2, 2496}},
        {"15060040001", {u8"静脉定位器", DA15060040001, 5, 82856}},
        {"15060040002", {u8"血压仪", DA15060040002, 4, 48941}},
        {"15060040003", {u8"血氧仪", DA15060040003, 5, 63279}},
        {"15060040004", {u8"呼吸机", DA15060040004, 6, 471166}},
        {"15060080001", {u8"苹果", DA15060080001, 2, 2048}},
        {"15060080002", {u8"酸奶", DA15060080002, 1, 855}},
        {"15060080003", {u8"基础蛋白粉", DA15060080003, 1, 912}},
        {"15060080004", {u8"无糖缓释能量棒", DA15060080004, 2, 1837}},
        {"15060080005", {u8"生津柠檬茶", DA15060080005, 4, 20199}},
        {"15060080006", {u8"纯净水", DA15060080006, 2, 1743}},
        {"15060080007", {u8"昴星干脆面", DA15060080007, 1, 875}},
        {"15060080008", {u8"清新橘味能量凝胶", DA15060080008, 4, 23456}},
        {"15060080009", {u8"野外能量棒", DA15060080009, 2, 2613}},
        {"15060080010", {u8"香喷喷炒面", DA15060080010, 3, 9352}},
        {"15060080011", {u8"可乐", DA15060080011, 3, 9473}},
        {"15060080012", {u8"果味乳清蛋白粉", DA15060080012, 2, 2496}},
        {"15060080013", {u8"军用罐头", DA15060080013, 3, 12536}},
        {"15060080014", {u8"咖啡", DA15060080014, 5, 72533}},
        {"15060080015", {u8"奥莉薇娅香槟", DA15060080015, 6, 358645}},
        {"15060080016", {u8"大豆蛋白粉包", DA15060080016, 3, 9473}},
        {"15070010001", {u8"U盘", DA15070010001, 3, 9380}},
        {"15070010002", {u8"存储卡", DA15070010002, 3, 7961}},
        {"15070010003", {u8"外接插卡口", DA15070010003, 2, 2748}},
        {"15070010004", {u8"无价值资料", DA15070010004, 2, 2177}},
        {"15070010005", {u8"建筑图纸1号", DA15070010005, 2, 2702}},
        {"15070010006", {u8"建筑图纸2号", DA15070010006, 2, 3435}},
        {"15070010007", {u8"建筑图纸3号", DA15070010007, 2, 3395}},
        {"15070010008", {u8"建筑图纸4号", DA15070010008, 2, 3485}},
        {"15070010009", {u8"建筑图纸5号", DA15070010009, 2, 2748}},
        {"15070040001", {u8"资料：设计图纸", DA15070040001, 5, 71384}},
        {"15070040002", {u8"资料：商业文件", DA15070040002, 3, 7961}},
        {"15070040003", {u8"实验数据", DA15070040003, 6, 240258}},
        {"15070050001", {u8"量子存储", DA15070050001, 6, 291888}},
        {"15070050002", {u8"资料：军事情报", DA15070050002, 4, 16942}},
        {"15070050003", {u8"情报文件", DA15070050003, 3, 11445}},
        {"15080010001", {u8"断裂的公牛角", NULL, 2, 4210}},
        {"15080010002", {u8"精致耳坠", NULL, 2, 3889}},
        {"15080010003", {u8"非洲鼓", DA15080010003, 2, 3706}},
        {"15080010004", {u8"太阳碟", DA15080010004, 2, 4545}},
        {"15080040001", {u8"棘龙爪化石", DA15080040001, 6, 368465}},
        {"15080040002", {u8"海盗弯刀", DA15080040002, 4, 29047}},
        {"15080040003", {u8"犄角墙饰", DA15080040003, 4, 23148}},
        {"15080040004", {u8"残弹挂坠", DA15080040004, 2, 3025}},
        {"15080040005", {u8"非洲木雕", DA15080040005, 2, 3626}},
        {"15080040006", {u8"青铜茶壶", DA15080040006, 3, 13564}},
        {"15080050001", {u8"后妃耳环", DA15080050001, 4, 17806}},
        {"15080050002", {u8"纯金打火机", DA15080050002, 5, 65430}},
        {"15080050003", {u8"滑膛枪展品", DA15080050003, 6, 669130}},
        {"15080050004", {u8"功绩勋章", DA15080050004, 5, 86543}},
        {"15080050005", {u8"酋长的面具", DA15080050005, 2, 3462}},
        {"15080050006", {u8"非洲之心", DA15080050006, 6, 13141314}},
        {"15080050007", {u8"锈迹斑斑的海盗铜币", DA15080050007, 2, 2326}},
        {"15080050008", {u8"古怪的海盗银币", DA15080050008, 3, 8885}},
        {"15080050009", {u8"亮闪闪的海盗金币", DA15080050009, 5, 61304}},
        {"15080050010", {u8"万足金条", DA15080050010, 6, 351478}},
        {"15080050011", {u8"古老的海盗望远镜", DA15080050011, 3, 12125}},
        {"15080050012", {u8"“起舞的女郎”挂饰", DA15080050012, 3, 11362}},
        {"15080050013", {u8"雷斯的乐谱本", DA15080050013, 5, 86620}},
        {"15080050014", {u8"赛伊德的怀表", DA15080050014, 6, 228246}},
        {"15080050015", {u8"阿萨拉特色酒杯", DA15080050015, 5, 66631}},
        {"15080050016", {u8"阿萨拉特色酒壶", DA15080050016, 4, 33394}},
        {"15080050017", {u8"阿萨拉特色陶瓷", DA15080050017, 2, 5093}},
        {"15080050018", {u8"黄金饰章", DA15080050018, 4, 27580}},
        {"15080050019", {u8"酒店宣传海报", DA15080050019, 2, 4109}},
        {"15080050020", {u8"阿萨拉新闻周刊", DA15080050020, 2, 5053}},
        {"15080050021", {u8"阿萨拉时尚周刊", DA15080050021, 3, 17853}},
        {"15080050022", {u8"阿萨拉娱乐月刊", DA15080050022, 2, 4515}},
        {"15080050023", {u8"初级子弹生产零件", DA15080050023, 3, 14398}},
        {"15080050024", {u8"中级子弹生产零件", DA15080050024, 4, 19757}},
        {"15080050025", {u8"高级子弹生产零件", DA15080050025, 5, 61840}},
        {"15080050026", {u8"三角洲特种部队：黑鹰坠落-战队之刃", DA15080050026, 3, 8362}},
        {"15080050027", {u8"三角洲特种部队：刺刀特遣队", DA15080050027, 3, 12145}},
        {"15080050028", {u8"三角洲特种部队：黑鹰坠落", DA15080050028, 5, 61304}},
        {"15080050029", {u8"三角洲特种部队：大地勇士", DA15080050029, 4, 18670}},
        {"15080050030", {u8"曼德尔超算单元", DA15080050030, 6, 2135824}},
        {"15080050031", {u8"便携军用雷达", DA15080050031, 6, 2154765}},
        {"15080050032", {u8"军用信息终端", DA15080050032, 6, 905135}},
        {"15080050033", {u8"军用卫星通讯仪", DA15080050033, 5, 198062}},
        {"15080050034", {u8"单反相机", DA15080050034, 5, 132355}},
        {"15080050035", {u8"军用望远镜", DA15080050035, 5, 99546}},
        {"15080050036", {u8"军用热像仪", DA15080050036, 4, 80151}},
        {"15080050037", {u8"广角镜头", DA15080050037, 4, 55437}},
        {"15080050038", {u8"专业声卡", DA15080050038, 4, 41281}},
        {"15080050039", {u8"电子温度计", DA15080050039, 3, 13000}},
        {"15080050040", {u8"主战坦克模型", DA15080050040, 6, 2254864}},
        {"15080050041", {u8"步战车模型", DA15080050041, 6, 1386437}},
        {"15080050042", {u8"名贵机械表", DA15080050042, 6, 223654}},
        {"15080050043", {u8"仪典匕首", DA15080050043, 4, 124554}},
        {"15080050044", {u8"绝密服务器", DA15080050044, 6, 2189874}},
        {"15080050045", {u8"加密路由器", DA15080050045, 4, 48388}},
        {"15080050046", {u8"扑克牌-10", DA15080050046, 1, 910}},
        {"15080050047", {u8"扑克牌-9", DA15080050047, 1, 909}},
        {"15080050048", {u8"扑克牌-8", DA15080050048, 1, 908}},
        {"15080050049", {u8"扑克牌-7", DA15080050049, 1, 907}},
        {"15080050050", {u8"扑克牌-6", DA15080050050, 1, 906}},
        {"15080050051", {u8"扑克牌-5", DA15080050051, 1, 905}},
        {"15080050052", {u8"扑克牌-4", DA15080050052, 1, 904}},
        {"15080050053", {u8"扑克牌-3", DA15080050053, 1, 903}},
        {"15080050054", {u8"扑克牌-2", DA15080050054, 1, 902}},
        {"15080050055", {u8"扑克牌-A", DA15080050055, 1, 901}},
        {"15080050056", {u8"资料残页", DA15080050056, 1, 814}},
        {"15080050057", {u8"无菌敷料包", DA15080050057, 4, 10260}},
        {"15080050058", {u8"自动体外除颤器", DA15080050058, 6, 1401546}},
        {"15080050059", {u8"扑克牌-小王", DA15080050059, 1, 999}},
        {"15080050060", {u8"扑克牌-大王", DA15080050060, 1, 1000}},
        {"15080050061", {u8"云存储阵列", DA15080050061, 6, 1389546}},
        {"15080050062", {u8"阵列服务器", DA15080050062, 5, 589425}},
        {"15080050063", {u8"哈夫克机密档案", DA15080050063, 5, 20423}},
        {"15080050064", {u8"阿萨拉卫队机密档案", DA15080050064, 4, 28632}},
        {"15080050065", {u8"骨锯", DA15080050065, 3, 15426}},
        {"15080050066", {u8"扫拖一体机器人", DA15080050066, 6, 2035478}},
        {"15080050067", {u8"强力吸尘器", DA15080050067, 6, 1452358}},
        {"15080050068", {u8"胶囊咖啡机套组", DA15080050068, 4, 52183}},
        {"15080050069", {u8"高级咖啡豆", DA15080050069, 6, 165834}},
        {"15080050070", {u8"三角洲特种部队：黑鹰坠落（盒装版）", DA15080050070, 4, 35842}},
        {"15080050071", {u8"盒装挂耳咖啡", DA15080050071, 5, 87612}},
        {"15080050072", {u8"摩卡咖啡壶", DA15080050072, 3, 13254}},
        {"15080050073", {u8"维生素泡腾片", DA15080050073, 3, 10576}},
        {"15080050074", {u8"英式袋泡茶", DA15080050074, 3, 10258}},
        {"15080050075", {u8"木雕烟斗", DA15080050075, 3, 13152}},
        {"15080050076", {u8"糖三角", DA15080050076, 3, 8958}},
        {"15080050077", {u8"调料套组", DA15080050077, 2, 5894}},
        {"15080050078", {u8"袋装咖啡豆", DA15080050078, 2, 4658}},
        {"15080050079", {u8"当地再制咖啡", DA15080050079, 2, 2593}},
        {"15080050080", {u8"强力胶", DA15080050080, 2, 2548}},
        {"15080050081", {u8"胡椒瓶", DA15080050081, 1, 1685}},
        {"15080050082", {u8"本地特色首饰", DA15080050082, 5, 398896}},
        {"15080050083", {u8"座钟", DA15080050083, 5, 210497}},
        {"15080050084", {u8"石工锤", DA15080050084, 2, 11254}},
        {"15080050085", {u8"羊角锤", DA15080050085, 1, 3458}},
        {"15080050086", {u8"一盒钉子", DA15080050086, 1, 2534}},
        {"15080050087", {u8"手锯", DA15080050087, 2, 10546}},
        {"15080050088", {u8"大型电台", DA15080050088, 5, 420452}},
        {"15080050089", {u8"军用弹道计算机", DA15080050089, 5, 97196}},
        {"15080050090", {u8"高速固态硬盘", DA15080050090, 5, 79548}},
        {"15080050091", {u8"便携音响", DA15080050091, 4, 36452}},
        {"15080050092", {u8"卫队金扳指", DA15080050092, 5, 69842}},
        {"15080050093", {u8"优秀雇员奖杯", DA15080050093, 5, 68458}},
        {"15080050094", {u8"赛伊德的手弩", DA15080050094, 5, 88354}},
        {"15080050095", {u8"脑机控制端子", DA15080050095, 5, 59954}},
        {"15080050096", {u8"军情录音", DA15080050096, 3, 22025}},
        {"15080050097", {u8"复苏呼吸机", DA15080050097, 6, 2205486}},
        {"15080050098", {u8"微型反应炉", DA15080050098, 6, 2254624}},
        {"15080050099", {u8"装甲车电池", DA15080050099, 6, 1426482}},
        {"15080050100", {u8"动力电池组", DA15080050100, 6, 1502846}},
        {"15080050101", {u8"固体燃料", DA15080050101, 5, 72533}},
        {"15080050102", {u8"信号棒", DA15080050102, 4, 30809}},
        {"15080050103", {u8"燃气喷灯", DA15080050103, 4, 45252}},
        {"15080050105", {u8"军用露营灯", DA15080050105, 4, 60928}},
        {"15080050106", {u8"便携生存套组", DA15080050106, 4, 32475}},
        {"15080050107", {u8"狩猎火柴", DA15080050107, 3, 9520}},
        {"15080050108", {u8"多用途电池", DA15080050108, 3, 9473}},
        {"15080050109", {u8"轻型户外炉具", DA15080050109, 3, 24376}},
        {"15080050110", {u8"充电电池组", DA15080050110, 2, 3548}},
        {"15080050111", {u8"9V电池", DA15080050111, 2, 2613}},
        {"15080050112", {u8"盒装蜡烛", DA15080050112, 1, 2154}},
        {"15080050113", {u8"医疗机械人", DA15080050113, 6, 1331651}},
        {"15080050114", {u8"人工膝关节", DA15080050114, 4, 32584}},
        {"15080050115", {u8"体内除颤器", DA15080050115, 5, 61546}},
        {"15080050116", {u8"电子显微镜", DA15080050116, 3, 15354}},
        {"15080050117", {u8"离心机", DA15080050117, 4, 81564}},
        {"15080050118", {u8"紫外线灯", DA15080050118, 5, 97634}},
        {"15080050119", {u8"植物样本", DA15080050119, 4, 23845}},
        {"15080050120", {u8"雷斯的留声机", DA15080050120, 6, 1349516}},
        {"15080050121", {u8"万金泪冠", DA15080050121, 6, 2196457}},
        {"15080050122", {u8"“天圆地方”", DA15080050122, 6, 525843}},
        {"15080050123", {u8"“纵横”", DA15080050123, 6, 2216572}},
        {"15080050124", {u8"阿萨拉特色提灯", DA15080050124, 4, 48615}},
        {"15080050125", {u8"曼德尔单元", DA15080050125, 5, 100000}},
        {"15080050126", {u8"卫星电话", DA15080050126, 5, 89568}},
        {"15080050127", {u8"生化培养箱", DA15080050127, 4, 75843}},
        {"15080050128", {u8"ECMO", DA15080050128, 6, 2157502}},
        {"15080050129", {u8"心脏支架", DA15080050129, 5, 81439}},
        {"15080050130", {u8"电动马达", DA15080050130, 4, 239977}},
        {"15080050131", {u8"“钻石”鱼子酱", DA15080050131, 6, 184852}},
        {"15080050132", {u8"“蓝宝石”龙舌兰", DA15080050132, 5, 85792}},
        {"15080050133", {u8"珠宝头冠", DA15080050133, 5, 152932}},
        {"15080050134", {u8"马赛克灯台", DA15080050134, 4, 152023}},
        {"15080050135", {u8"荷美尔陶俑", DA15080050135, 5, 96370}},
        {"15080050136", {u8"鳄鱼蛋", DA15080050136, 4, 30814}},
        {"15080050137", {u8"发条八音盒", DA15080050137, 5, 62397}},
        {"15080050138", {u8"金枝桂冠", DA15080050138, 5, 90376}},
        {"15080050139", {u8"图腾箭矢", DA15080050139, 4, 19742}},
        {"15080050140", {u8"藏秘筒", DA15080050140, 5, 60639}},
        {"15080050141", {u8"高性能火药", DA15080050141, 5, 89452}},
        {"15080050142", {u8"海洋之泪", DA15080050142, 6, 10881088}},
        {"15080050143", {u8"三角蚌小珍珠", DA15080050143, 5, 59750}},
        {"15080050144", {u8"浮力补偿设备", DA15080050144, 6, 1500000}},
        {"15080050145", {u8"监狱身份卡", DA15080050145, 5, 80000}},
        {"15080050146", {u8"巴克什工作签证", DA15080050146, 5, 80000}},
        {"15080050147", {u8"航天基地工卡", DA15080050147, 5, 80000}},
        {"15080050148", {u8"潮汐监狱地图-1", DA15080050148, 5, 10746}},
        {"15080050149", {u8"潮汐监狱地图-2", DA15080050149, 5, 31845}},
        {"15080050150", {u8"潮汐监狱地图-3", DA15080050150, 5, 82381}},
        {"15080050151", {u8"潮汐监狱地图-4", DA15080050151, 6, 310249}},
        {"15080050152", {u8"Relink脑机实验数据-雷恩", NULL, 3, 7269}},
        {"15080050153", {u8"Relink脑机实验数据-老千", NULL, 3, 9900}},
        {"15080050154", {u8"Relink脑机实验数据-白老头", NULL, 3, 8973}},
        {"15080050155", {u8"Relink脑机实验数据-锤哥", NULL, 4, 15735}},
        {"15080050156", {u8"Relink脑机实验数据-加文", NULL, 4, 15461}},
        {"15080050157", {u8"Relink脑机实验数据-安迪", NULL, 4, 19575}},
        {"15080050158", {u8"Relink脑机实验数据-呐喊先生", NULL, 4, 18320}},
        {"15080050159", {u8"Relink2.0脑机实验数据-阿明长老", NULL, 5, 60649}},
        {"15080050160", {u8"Relink2.0脑机实验数据-准神", NULL, 5, 55225}},
        {"15080050161", {u8"Alpha脑机实验数据-渡鸦", DA15080050161, 6, 185302}},
        {"15080050162", {u8"营养粥罐头", DA15080050162, 5, 62849}},
        {"15080050163", {u8"海鲜粥罐头", DA15080050163, 5, 61585}},
        {"15080050164", {u8"渡鸦项坠", DA15080050164, 5, 63471}},
        {"15080050165", {u8"金笔", DA15080050165, 5, 65862}},
        {"15080050166", {u8"印象派名画", DA15080050166, 6, 2216389}},
        {"15080050167", {u8"定位接收器", DA15080050167, 6, 194869}},
        {"15080050168", {u8"军用网络模块", DA15080050168, 5, 63570}},
        {"15080050169", {u8"高性能燃油", DA15080050169, 5, 153841}},
        {"15080050170", {u8"已封存音源", DA15080050170, 6, 529743}},
        {"15080050171", {u8"军用地图匣", DA15080050171, 5, 160027}},
        {"15080050172", {u8"袖珍录像带", DA15080050172, 4, 24715}},
        {"15080050173", {u8"“雷明顿”打字机", DA15080050173, 6, 1620386}},
        {"15080050174", {u8"陆军万用表", DA15080050174, 5, 70285}},
        {"15080050175", {u8"电子脚镣", DA15080050175, 6, 207683}},
        {"15080050176", {u8"试制聚变供能单元", DA15080050176, 6, 2238921}},
        {"15080050177", {u8"高能瓦斯罐", DA15080050177, 6, 554025}},
        {"15080050178", {u8"超声波切割刀", DA15080050178, 6, 210731}},
        {"15080050179", {u8"液压破门器", DA15080050179, 5, 87582}},
        {"15080050180", {u8"飞行员眼镜", DA15080050180, 5, 86419}},
        {"15080050181", {u8"残缺的档案", DA15080050181, 4, 31340}},
        {"15080050182", {u8"典雅咖啡杯", DA15080050182, 4, 20158}},
        {"15080050183", {u8"小糖人姜饼人", DA15080050183, 4, 30815}},
        {"15080050184", {u8"名窑瓷器", DA15080050184, 6, 1573916}},
        {"15080050185", {u8"黄金鳄鱼头雕像", DA15080050185, 6, 548662}},
        {"15080050186", {u8"恒星敏感器", DA15080050186, 6, 192953}},
        {"15080050187", {u8"便携式生命支持系统", DA15080050187, 6, 682931}},
        {"15080050188", {u8"航天测试数据", DA15080050188, 5, 79053}},
        {"15080050189", {u8"脑机头戴设备", DA15080050189, 5, 217976}},
        {"15080050190", {u8"电子氟化液", DA15080050190, 5, 225683}},
        {"15080050191", {u8"A作战计划书", DA15080050191, 5, 105912}},
        {"15080050192", {u8"便携氧气筒", DA15080050192, 5, 167340}},
        {"15080050193", {u8"鸟雕", DA15080050193, 3, 11543}},
        {"15080050194", {u8"腕带", DA15080050194, 3, 10945}},
        {"15080050195", {u8"哮喘吸入器", DA15080050195, 5, 75073}},
        {"15080050196", {u8"暗星燃料单元", DA15080050196, 6, 1500000}},
        {"15080050197", {u8"勇者之证", DA15080050197, 6, 1961412}},
        {"15080050198", {u8"赤枭档案", DA15080050198, 5, 250000}},
        {"15080050199", {u8"赛伊德模式门票-小兵", DA15080050199, 5, 8888}},
        {"15080050200", {u8"赛伊德模式门票-巴克什机密", DA15080050200, 5, 8888}},
        {"15080050201", {u8"赛伊德模式门票-巴克什绝密", NULL, 5, 8888}},
        {"15080050202", {u8"航天码头boss门票-金色", DA15080050202, 5, 8888}},
        {"15080050203", {u8"损坏的A级工卡", DA15080050203, 4, 29979}},
        {"15080050204", {u8"空白存储", DA15080050204, 6, 500000}},
        {"15080050205", {u8"数据密钥", DA15080050205, 6, 500000}},
        {"15080050206", {u8"磁化的A级工卡", DA15080050206, 4, 29979}},
        {"15080050207", {u8"断裂的A级工卡", DA15080050207, 4, 29979}},
        {"15080050208", {u8"磨损的B级工卡", DA15080050208, 4, 29979}},
        {"15080050209", {u8"划伤的B级工卡", DA15080050209, 4, 29979}},
        {"15080050210", {u8"航天冷却剂", DA15080050210, 5, 92883}},
        {"15080050211", {u8"飞秒激光器", DA15080050211, 6, 595746}},
        {"15080050212", {u8"检眼镜", DA15080050212, 5, 118304}},
        {"15080050213", {u8"工牌", DA15080050213, 3, 8490}},
        {"15080050214", {u8"急救喷雾", DA15080050214, 4, 20578}},
        {"15080050215", {u8"电动牙刷", DA15080050215, 4, 21935}},
        {"15080050216", {u8"加密手记", DA15080050216, 4, 26835}},
        {"15080050217", {u8"无线耳机", DA15080050217, 3, 9825}},
        {"15080050218", {u8"鼻通", DA15080050218, 4, 30273}},
        {"15080050219", {u8"爽身粉", DA15080050219, 4, 29981}},
        {"15080050220", {u8"测距仪", DA15080050220, 6, 1500000}},
        {"15080050221", {u8"反应堆冷却核心", DA15080050221, 6, 2284792}},
        {"15080050222", {u8"浓缩铀样本", DA15080050222, 6, 1558671}},
        {"15080050223", {u8"微型燃料棒", DA15080050223, 5, 110943}},
        {"15080050224", {u8"等离子切割机", DA15080050224, 6, 387432}},
        {"15080050225", {u8"便携式同位素识别仪", DA15080050225, 5, 183854}},
        {"15080050226", {u8"军事通行证", DA15080050226, 5, 75044}},
        {"15080050227", {u8"输液加温器", DA15080050227, 4, 29503}},
        {"15080050228", {u8"便携燃料瓶", DA15080050228, 3, 9958}},
        {"15080050229", {u8"部队饰章", DA15080050229, 3, 8930}},
        {"15080050230", {u8"纵横棋子车", DA15080050230, 6, 450000}},
        {"15080050231", {u8"纵横棋钟", DA15080050231, 6, 1200000}},
        {"15080050232", {u8"纵横棋子马", DA15080050232, 6, 250000}},
        {"15080050233", {u8"哈夫克特工信息装备", DA15080050233, 5, 128379}},
        {"15080050234", {u8"核电池", DA15080050234, 5, 53682}},
        {"15080050235", {u8"阿尤尔咖啡机", DA15080050235, 6, 1312358}},
        {"15080050236", {u8"外接数据卡", DA15080050236, 4, 18936}},
        {"15080050237", {u8"中子探测器", DA15080050237, 6, 486824}},
        {"15080050238", {u8"医用吻合器", DA15080050238, 3, 7246}},
        {"15080050239", {u8"无名氏诗集", DA15080050239, 3, 9348}},
        {"15080050240", {u8"证物光碟", DA15080050240, 3, 7324}},
        {"15080050241", {u8"鱼月徽权杖首", DA15080050241, 6, 1284648}},
        {"15080050242", {u8"起舞的女郎挂饰", DA15080050242, 5, 88888}},
        {"15080050243", {u8"“王后”棋子", DA15080050243, 6, 250000}},
        {"15080090001", {u8"诺翁秘钥", NULL, 2, 3889}},
        {"15080090002", {u8"诺翁芯片", NULL, 2, 4545}},
        {"15090010001", {u8"武器货单", DA15090010001, 1, 1469}},
        {"15090010002", {u8"化学废物资料", DA15090010002, 1, 1472}},
        {"15090010003", {u8"行政楼建筑布局图", DA15090010003, 1, 1476}},
        {"15090010004", {u8"哈夫克门禁密钥", DA15090010004, 1, 1483}},
        {"15090010005", {u8"哈夫克致雷斯先生", DA15090010005, 1, 1493}},
        {"15090010006", {u8"破解版密钥", DA15090010006, 1, 80000}},
        {"15090010007", {u8"大坝各部门写给弗里曼的感谢信", DA15090010007, 1, 1519}},
        {"15090010008", {u8"损坏的曼德尔砖", DA15090010008, 1, 19909}},
        {"15090010009", {u8"卫星通信天线", DA15090010009, 1, 1495}},
        {"15090010010", {u8"日记情报", DA15090010010, 1, 1518}},
        {"15090010011", {u8"坠落在长弓溪谷的巨鲸", DA15090010011, 1, 1481}},
        {"15090010012", {u8"哈夫克赫菲斯托斯动力公司——致阿萨拉最伟大的将军", DA15090010012, 1, 1509}},
        {"15090010013", {u8"新雷达站的最近报告", DA15090010013, 1, 1477}},
        {"15090010014", {u8"货物清单", DA15090010014, 1, 1511}},
        {"15090010015", {u8"阿萨拉卫队的武器进货报告", DA15090010015, 1, 1484}},
        {"15090010016", {u8"往事", DA15090010016, 1, 1461}},
        {"15090010017", {u8"长弓溪谷的情报", DA15090010017, 1, 1503}},
        {"15090010018", {u8"烤肉饭的请求", DA15090010018, 1, 1484}},
        {"15090010019", {u8"哈夫克致拜伦医生", DA15090010019, 1, 1469}},
        {"15090010020", {u8"曼德尔砖设计图纸", DA15090010020, 5, 71384}},
        {"15090010021", {u8"曼德尔砖设计图纸", DA15090010021, 5, 71384}},
        {"15090010022", {u8"破损军用电台", DA15090010022, 5, 90000}},
        {"15090010023", {u8"征兵传单", DA15090010023, 1, 1468}},
        {"15090010024", {u8"军情照片", DA15090010024, 1, 1953}},
        {"15090010025", {u8"英雄画报", DA15090010025, 1, 1468}},
        {"15090010026", {u8"人像照片", DA15090010026, 1, 1864}},
        {"15090010027", {u8"弗里曼的日记", DA15090010027, 1, 1469}},
        {"15090010028", {u8"弗里曼的香烟", DA15090010028, 1, 1502}},
        {"15090010029", {u8"“聆听者”窃听U盘", DA15090010029, 2, 2466}},
        {"15090010030", {u8"古老的海盗望远镜", DA15090010030, 3, 2502}},
        {"15090010031", {u8"锈迹斑斑的海盗金币", DA15090010031, 4, 7326}},
        {"15090010032", {u8"《安妮女王复仇号》桌游", DA15090010032, 3, 3798}},
        {"15090010033", {u8"奥莉薇娅香槟", DA15090010033, 3, 3761}},
        {"15090010034", {u8"游戏光碟：三角洲特种部队6", DA15090010034, 2, 2512}},
        {"15090010035", {u8"游戏光碟：三角洲特种部队4", DA15090010035, 2, 2481}},
        {"15090010036", {u8"游戏光碟：黑鹰坠落", DA15090010036, 2, 2519}},
        {"15090010037", {u8"游戏光碟：大地勇士", DA15090010037, 2, 2489}},
        {"15090010038", {u8"哈夫克的闪存盘", DA15090010038, 1, 1458}},
        {"15090010039", {u8"伊芙兰羊奶", DA15090010039, 1, 1486}},
        {"15090010040", {u8"机械工蜂模型", DA15090010040, 5, 55278}},
        {"15090010041", {u8"医疗无人机", DA15090010041, 3, 26070}},
        {"15090010042", {u8"阿萨拉军事情报", DA15090010042, 3, 3770}},
        {"15090010043", {u8"雷斯的乐谱本", DA15090010043, 4, 89112}},
        {"15090010044", {u8"怀表", DA15090010044, 4, 89210}},
        {"15090010045", {u8"阿萨拉特色酒杯", DA15090010045, 4, 1493}},
        {"15090010046", {u8"阿萨拉特色酒壶", DA15090010046, 4, 1503}},
        {"15090010047", {u8"阿萨拉特色陶瓷", DA15090010047, 2, 1473}},
        {"15090010048", {u8"三角洲特色匕首", DA15090010048, 4, 1468}},
        {"15090010049", {u8"三角洲珍藏项链", DA15090010049, 1, 1486}},
        {"15090010050", {u8"黑鹰直升机合金模型", DA15090010050, 1, 1466}},
        {"15090010051", {u8"森林酒店宣传海报", DA15090010051, 2, 1509}},
        {"15090010052", {u8"阿萨拉新闻周刊", DA15090010052, 2, 1506}},
        {"15090010053", {u8"阿萨拉时尚周刊", DA15090010053, 2, 1506}},
        {"15090010054", {u8"阿萨拉娱乐月刊", DA15090010054, 2, 1507}},
        {"15090010055", {u8"“塞塔”、“乌姆”神鸟模型", DA15090010055, 3, 1511}},
        {"15090010056", {u8"三角洲特种部队生存手册", DA15090010056, 2, 1517}},
        {"15090010057", {u8"电子干扰器", DA15090010057, 4, 1463}},
        {"15090010058", {u8"摄像头", DA15090010058, 4, 7326}},
        {"15090010059", {u8"阿萨拉卫队黄金打火机", NULL, 4, 14099}},
        {"15090010060", {u8"0号球衣", NULL, 1, 1506}},
        {"15090010061", {u8"破烂球鞋", NULL, 1, 1462}},
        {"15090010062", {u8"废料杠铃", NULL, 1, 1484}},
        {"15090010063", {u8"废料篮球", NULL, 1, 1508}},
        {"15090010064", {u8"哈夫克的笔记本电脑", NULL, 1, 1473}},
        {"15090010065", {u8"洛伦佐的雪茄", NULL, 1, 1502}},
        {"15090010066", {u8"病毒闪存盘", DA15090010066, 1, 1472}},
        {"15090010067", {u8"观测站建筑布局图", DA15090010067, 4, 7388}},
        {"15090010068", {u8"大变电站电路图", DA15090010068, 1, 1481}},
        {"15090010070", {u8"女儿写给爸爸的信", NULL, 4, 7377}},
        {"15090010071", {u8"小纸条", NULL, 4, 7343}},
        {"15090010072", {u8"一根金条", DA15090010072, 1, 1469}},
        {"15090010073", {u8"军用导弹", DA15090010073, 5, 1521}},
        {"15090010074", {u8"损坏版大坝内部维修间钥匙", DA15090010074, 1, 1511}},
        {"15090010075", {u8"火车班次表", NULL, 1, 1504}},
        {"15090010076", {u8"村民的空样本试管", NULL, 1, 1501}},
        {"15090010077", {u8"样本试管", DA15090010077, 1, 1889}},
        {"15090010078", {u8"监控手机", DA15090010078, 1, 1502}},
        {"15090010079", {u8"破损的磁盘阵列", DA15090010079, 1, 1507}},
        {"15090910016", {u8"当地小报", DA15090910016, 1, 1765}},
        {"15090910017", {u8"私密笔记簿", DA15090910017, 2, 4248}},
        {"15090910018", {u8"阿萨拉卫队货运记录", DA15090910018, 2, 1}},
        {"15090910019", {u8"物流信息单", DA15090910019, 1, 989}},
        {"15090910020", {u8"政府军和阿萨拉卫队对峙照片", DA15090910020, 2, 1}},
        {"15090910021", {u8"暴乱照片", DA15090910021, 2, 1}},
        {"15090910022", {u8"签章联运单", DA15090910022, 2, 3845}},
        {"15090910023", {u8"个人信笺", DA15090910023, 2, 2986}},
        {"15090910024", {u8"委托信笺", DA15090910024, 2, 1765}},
        {"15090910025", {u8"定制信息终端", DA15090910025, 2, 75000}},
        {"15090910026", {u8"已配置好的终端调谐器", DA15090910026, 1, 1765}},
        {"15090910027", {u8"破门设备", NULL, 1, 1765}},
        {"15090910028", {u8"合作行动炸弹", NULL, 1, 1765}},
        {"15090910029", {u8"遥控炸药", DA15090910029, 2, 80000}},
        {"15090910030", {u8"伪造的笔记本电脑", DA15090910030, 2, 1765}},
        {"15090910031", {u8"弗里曼的笔记本电脑", DA15090910031, 2, 1765}},
        {"15090910032", {u8"疑似香槟", DA15090910032, 2, 1765}},
        {"15090910033", {u8"火箭工程样稿", DA15090910033, 2, 1765}},
        {"15090910034", {u8"航天材料样本", DA15090910034, 2, 1765}},
        {"15090910035", {u8"讯号收发机", DA15090910035, 2, 1765}},
        {"15090910036", {u8"梦想超算单元", DA15090910036, 2, 1765}},
        {"15090910037", {u8"列车通行文件", DA15090910037, 2, 1765}},
        {"15090910038", {u8"空包炮弹壳", DA15090910038, 2, 1765}},
        {"15090910039", {u8"精密存储卡", DA15090910039, 2, 1765}},
        {"15090910040", {u8"徽记急救包", DA15090910040, 2, 1765}},
        {"15090910041", {u8"强化电容", DA15090910041, 2, 1765}},
        {"15090910042", {u8"强化酒精", DA15090910042, 2, 1765}},
        {"15090910043", {u8"化学废物资料", NULL, 2, 1765}},
        {"15090910044", {u8"军事特情", DA15090910044, 2, 1765}},
        {"15090910045", {u8"特殊工具组", DA15090910045, 2, 1765}},
        {"15090910046", {u8"徽记医疗包", DA15090910046, 2, 1765}},
        {"15090910047", {u8"徽记便携手术包", DA15090910047, 2, 1765}},
        {"15090910048", {u8"行政楼建筑布局图", NULL, 2, 1765}},
        {"15090910049", {u8"阿萨拉卫兵掉落箱子", NULL, 2, 1765}},
        {"15090910050", {u8"特殊头盔套件", DA15090910050, 2, 1765}},
        {"15090910051", {u8"特殊香皂", DA15090910051, 2, 1765}},
        {"15090910052", {u8"武器货单", NULL, 2, 1765}},
        {"15090910053", {u8"病毒闪存盘", DA15090910053, 2, 1765}},
        {"15090910054", {u8"大变电站建筑图", DA15090910054, 2, 1765}},
        {"15090910055", {u8"损坏版磁盘阵列", DA15090910055, 2, 1765}},
        {"15090910056", {u8"大变电站电路图", NULL, 2, 1765}},
        {"15090910057", {u8"损坏的曼德尔砖", NULL, 2, 1765}},
        {"15090910058", {u8"徽记输液工具", DA15090910058, 2, 1765}},
        {"15090910059", {u8"徽记止痛片", DA15090910059, 2, 1765}},
        {"15090910060", {u8"徽记继电器", DA15090910060, 2, 1765}},
        {"15090910061", {u8"观测站建筑布局图", NULL, 2, 1765}},
        {"15090910062", {u8"监控手机", DA15090910062, 2, 1765}},
        {"15090910063", {u8"改装摄像头", DA15090910063, 2, 1765}},
        {"15090910064", {u8"强化电子干扰器", DA15090910064, 2, 1765}},
        {"15090910065", {u8"强化燃油", DA15090910065, 2, 1765}},
        {"15090910066", {u8"强化火药", DA15090910066, 2, 1765}},
        {"15090910067", {u8"徽记抗炎药", DA15090910067, 2, 1765}},
        {"15090910068", {u8"个人信笺", DA15090910068, 2, 1765}},
        {"15090910069", {u8"黄金斯芬克斯像", DA15090910069, 2, 1765}},
        {"15090910070", {u8"大坝军营部署计划", DA15090910070, 2, 1765}},
        {"15090910071", {u8"家族饰章", DA15090910071, 2, 1765}},
        {"15090910072", {u8"当地食品物资包", DA15090910072, 2, 1765}},
        {"15090910073", {u8"当地水质物资包", DA15090910073, 2, 1765}},
        {"15090910074", {u8"文物调度清单", DA15090910074, 2, 1765}},
        {"15090910075", {u8"哈夫克转运记录", DA15090910075, 2, 1765}},
        {"15090910076", {u8"放射性钻石", DA15090910076, 2, 1765}},
        {"15090910077", {u8"沿岸监测报告", DA15090910077, 2, 1765}},
        {"15090910078", {u8"医疗报告", DA15090910078, 2, 1765}},
        {"15090910079", {u8"特殊植物样本", DA15090910079, 2, 1765}},
        {"15090910080", {u8"瓶中信物", DA15090910080, 2, 1765}},
        {"15090910081", {u8"特殊燃料", DA15090910081, 2, 1765}},
        {"15090910082", {u8"阿萨拉信物", DA15090910082, 2, 1765}},
        {"15090910083", {u8"数据置换装置", DA15090910083, 2, 1765}},
        {"15090910084", {u8"机密线报1", DA15090910084, 2, 1765}},
        {"15090910085", {u8"高频变压器", DA15090910085, 2, 1765}},
        {"15090910086", {u8"机密线报2", DA15090910086, 2, 1765}},
        {"15090910087", {u8"纯净人工晶簇", DA15090910087, 6, 888888}},
        {"15090910088", {u8"侦察机器人", DA15090910088, 6, 75000}},
        {"15090910089", {u8"转运记录复制品", DA15090910089, 4, 150000}},
        {"15090910090", {u8"斯芬克斯像仿制品", DA15090910090, 4, 75000}},
        {"15090910091", {u8"红外监视器", DA15090910091, 5, 75000}},
        {"15090910092", {u8"地下工厂转运记录A", DA15090910092, 4, 1765}},
        {"15090910093", {u8"地下工厂转运记录B", DA15090910093, 4, 1765}},
        {"15090910094", {u8"武器转运计划", DA15090910094, 4, 1765}},
        {"15090910095", {u8"当地物产分析结论", DA15090910095, 4, 1765}},
        {"15090910096", {u8"监控记录A", DA15090910096, 4, 1765}},
        {"15090910097", {u8"监控记录B", DA15090910097, 4, 1765}},
        {"15090910098", {u8"监控记录C", DA15090910098, 4, 1765}},
        {"15090910099", {u8"“纵横”复制品", DA15090910099, 6, 1765}},
        {"15090910100", {u8"卫星电话改", DA15090910100, 5, 1765}},
        {"15090910101", {u8"高分子塑性材料", DA15090910101, 5, 1765}},
        {"15090910102", {u8"培养箱外壳", DA15090910102, 5, 1765}},
        {"15090910103", {u8"3D仿制隐秘协议箱", DA15090910103, 5, 75000}},
        {"15090910104", {u8"“重犯资料”", DA15090910104, 5, 100000}},
        {"15090910105", {u8"极度重犯档案", DA15090910105, 6, 1765}},
        {"15090910106", {u8"卫星通讯手机", DA15090910106, 6, 1765}},
        {"15090910107", {u8"改装金笔", DA15090910107, 5, 50000}},
        {"15090910108", {u8"哈夫克动向观察记录", DA15090910108, 4, 1765}},
        {"15090910109", {u8"哈夫克信息识别密钥", DA15090910109, 4, 1765}},
        {"15090910110", {u8"哈夫克屏蔽设备蓝图", DA15090910110, 4, 1765}},
        {"15090910111", {u8"哈夫克屏蔽设备控制器", DA15090910111, 4, 1765}},
        {"15090910112", {u8"反干扰装置", DA15090910112, 5, 75000}},
        {"15090910113", {u8"磨损的石工锤", DA15090910113, 4, 1765}},
        {"15090910114", {u8"遗落的金扳指", DA15090910114, 4, 1765}},
        {"15090910115", {u8"渡鸦的邀请函", DA15090910115, 4, 1765}},
        {"15090910116", {u8"斑驳的渡鸦项坠", DA15090910116, 4, 1765}},
        {"15090910117", {u8"哈夫克雇员证件", DA15090910117, 5, 75000}},
        {"15090910118", {u8"王子的老照片", DA15090910118, 4, 1765}},
        {"15090910119", {u8"王子的记事本", DA15090910119, 4, 1765}},
        {"15090910120", {u8"被涂改的监狱身份证", DA15090910120, 5, 1765}},
        {"15090910121", {u8"典狱长的证章", DA15090910121, 6, 1765}},
        {"15090910122", {u8"土质引火装置", DA15090910122, 5, 1765}},
        {"15090910123", {u8"土法烈性火药", DA15090910123, 5, 1765}},
        {"15090910124", {u8"脑机系列事件调查报告", DA15090910124, 5, 1765}},
        {"15090910125", {u8"定制除颤器", DA15090910125, 5, 1765}},
        {"15090910126", {u8"被填满的药剂包", DA15090910126, 5, 1765}},
        {"15090910127", {u8"紧急手术日志", DA15090910127, 5, 1765}},
        {"15090910128", {u8"全视之眼定位器", DA15090910128, 5, 75000}},
        {"15090910129", {u8"致盲手雷的模型", DA15090910129, 5, 1765}},
        {"15090910131", {u8"已离线的移动终端", DA15090910131, 5, 1765}},
        {"15090910132", {u8"雷斯的作战计划书", DA15090910132, 5, 1765}},
        {"15090910133", {u8"超感脑机运单复制品", DA15090910133, 5, 1765}},
        {"15090910134", {u8"超感脑机货运单-监狱", DA15090910134, 5, 1765}},
        {"15090910135", {u8"超感脑机货运单-巴克什", DA15090910135, 5, 1765}},
        {"15090910136", {u8"超感脑机货运单-航天基地", DA15090910136, 5, 1765}},
        {"15090910137", {u8"超感脑机原型机", DA15090910137, 5, 1765}},
        {"15090910138", {u8"出库记录：nc8炸药", DA15090910138, 5, 1765}},
        {"15090910139", {u8"爆炸物：军用炸药", DA15090910139, 5, 1765}},
        {"15090910140", {u8"爆炸物：燃油箱", DA15090910140, 5, 1765}},
        {"15090910141", {u8"爆炸物：军用炮弹", DA15090910141, 5, 1765}},
        {"15090910142", {u8"猎户座调查记录 #1", DA15090910142, 4, 1765}},
        {"15090910143", {u8"猎户座的间谍笔 #1", DA15090910143, 4, 1765}},
        {"15090910144", {u8"有夹层的怀表", DA15090910144, 4, 1765}},
        {"15090910146", {u8"雅各布的批复单", DA15090910146, 4, 1765}},
        {"15090910147", {u8"账户流水的拷贝", DA15090910147, 4, 1765}},
        {"15090910148", {u8"暗网交易及聊天记录", DA15090910148, 4, 1765}},
        {"15090910149", {u8"一盘监控录像", DA15090910149, 4, 1765}},
        {"15090910150", {u8"猎户座调查记录 #2", DA15090910150, 4, 1765}},
        {"15090910151", {u8"哈德森企划书的拷贝", DA15090910151, 4, 1765}},
        {"15090910152", {u8"特殊一次性相机", DA15090910152, 5, 50000}},
        {"15090910153", {u8"猎户座的通讯器", DA15090910153, 5, 1765}},
        {"15090910154", {u8"无人机工具箱", DA15090910154, 4, 1765}},
        {"15090910156", {u8"融合型AI移动终端", DA15090910156, 4, 1765}},
        {"15090910157", {u8"赛伊德的手记", DA15090910157, 4, 1765}},
        {"15090910158", {u8"典狱长的手记", DA15090910158, 4, 1765}},
        {"15090910159", {u8"暗星图纸复制品", DA15090910159, 4, 1765}},
        {"15090910160", {u8"运河航路图", DA15090910160, 4, 1765}},
        {"15090910161", {u8"卫星部件", DA15090910161, 5, 1765}},
        {"15090910162", {u8"家庭合照", DA15090910162, 4, 1765}},
        {"15090910163", {u8"作战计划书", DA15090910163, 4, 1765}},
        {"15090910164", {u8"针孔摄像装置", DA15090910164, 4, 1765}},
        {"15090910165", {u8"审讯录像", DA15090910165, 4, 1765}},
        {"15090910166", {u8"阿萨拉奖章", DA15090910166, 5, 1765}},
        {"15090910167", {u8"阿玛纳村冲突报导", DA15090910167, 4, 1765}},
        {"15090910168", {u8"模糊合照", DA15090910168, 4, 1765}},
        {"15090910169", {u8"推演日志", DA15090910169, 4, 1765}},
        {"15090910170", {u8"机密情报", DA15090910170, 4, 1765}},
        {"15090910171", {u8"回传图像", DA15090910171, 3, 1765}},
        {"15090910172", {u8"加密物证录音", DA15090910172, 4, 1765}},
        {"15090910173", {u8"放有解决方案的盒子", DA15090910173, 4, 1765}},
        {"15090910174", {u8"脑机实验日志-未署名", DA15090910174, 4, 1765}},
        {"15090910175", {u8"侦听模块", DA15090910175, 5, 1765}},
        {"15090910176", {u8"关于移花接木", DA15090910176, 4, 1765}},
        {"15090910177", {u8"归档信封", DA15090910177, 4, 1765}},
        {"15090910178", {u8"金玫瑰的复制品", DA15090910178, 5, 1765}},
        {"15090910179", {u8"兰登的事件报告1", DA15090910179, 4, 1765}},
        {"15090910180", {u8"兰登的留言", DA15090910180, 4, 1765}},
        {"15090910181", {u8"耗尽电量的无人机", DA15090910181, 4, 1765}},
        {"15090910182", {u8"兰登的事件报告2", DA15090910182, 4, 1765}},
        {"15090910183", {u8"战斗记录器", DA15090910183, 4, 1765}},
        {"15090910184", {u8"卢克的档案", DA15090910184, 4, 1765}},
        {"15090910185", {u8"声纹记录器", DA15090910185, 4, 1765}},
        {"15090910186", {u8"聆讯报告：乌姆斯运河事件", DA15090910186, 4, 1765}},
        {"15090910187", {u8"残缺的档案", DA15090910187, 4, 1765}},
        {"15090910188", {u8"卫队返回舱作战日志", DA15090910188, 4, 1765}},
        {"15090910189", {u8"手持激光设备", DA15090910189, 4, 1765}},
        {"15090910190", {u8"未击发的左轮", DA15090910190, 4, 1765}},
        {"15090910191", {u8"脑机常备药", DA15090910191, 5, 1765}},
        {"15090910192", {u8"脑机传输设备", DA15090910192, 5, 1765}},
        {"15090910193", {u8"人工晶簇复制品", DA15090910193, 5, 1765}},
        {"15090910194", {u8"染血的留言条", DA15090910194, 4, 1765}},
        {"15090910195", {u8"花哨的预告信", DA15090910195, 4, 1765}},
        {"15090910197", {u8"被弃置的剧本", DA15090910197, 4, 1765}},
        {"15090910198", {u8"写在终端上的告白信", DA15090910198, 4, 1765}},
        {"15090910199", {u8"加密U盘", DA15090910199, 4, 1765}},
        {"15090910200", {u8"电台广播稿件", DA15090910200, 4, 1765}},
        {"15090910201", {u8"有雷斯戳记的金条", DA15090910201, 5, 1765}},
        {"15090910202", {u8"我的日记", DA15090910202, 4, 1765}},
        {"15090910203", {u8"残缺的核电站通讯记录", DA15090910203, 4, 1765}},
        {"15090910204", {u8"液氮的事件记录1", DA15090910204, 4, 1765}},
        {"15090910205", {u8"辐射监测终端", DA15090910205, 4, 35000}},
        {"15090910206", {u8"液氮的事件记录2", DA15090910206, 4, 1765}},
        {"15090910207", {u8"液氮的事件记录3", DA15090910207, 4, 1765}},
        {"15090910208", {u8"无名的作战记录", DA15090910208, 4, 1765}},
        {"15090910209", {u8"哈德森笔记本上撕下来的纸", DA15090910209, 4, 1765}},
        {"15090910210", {u8"Zoya的驻点日记", DA15090910210, 4, 1765}},
        {"15090910211", {u8"脑机存取日志", DA15090910211, 4, 1765}},
        {"15090910212", {u8"脑机实验体记录", DA15090910212, 4, 1765}},
        {"15090910213", {u8"H1000的墨镜", DA15090910213, 4, 1765}},
        {"15090910214", {u8"液氮的私人信件", DA15090910214, 4, 1765}},
        {"15090910215", {u8"液氮的事件记录：终", DA15090910215, 4, 1765}},
        {"15090910216", {u8"爆炸物处置手册", DA15090910216, 4, 1765}},
        {"15090910217", {u8"行车记录仪", DA15090910217, 4, 1765}},
        {"15090910218", {u8"手术知情同意书", DA15090910218, 4, 1765}},
        {"15090910219", {u8"阿萨拉飞行日记", DA15090910219, 4, 1765}},
        {"15090910220", {u8"沾血的手机", DA15090910220, 4, 1765}},
        {"15090910221", {u8"盆栽玫瑰", DA15090910221, 4, 1765}},
        {"15090910222", {u8"异变玫瑰", DA15090910222, 4, 1765}},
        {"15090910223", {u8"克拉拉的采访设备", DA15090910223, 4, 50000}},
        {"15090910224", {u8"采访申请函", DA15090910224, 4, 1765}},
        {"15090910225", {u8"克拉拉的采访手稿", DA15090910225, 4, 1765}},
        {"15090910226", {u8"哈夫克战车调度终端", DA15090910226, 4, 50000}},
        {"15090910227", {u8"洗消车巡逻日志", DA15090910227, 4, 1765}},
        {"15090910228", {u8"AZ3录音带-01", DA15090910228, 4, 1765}},
        {"15090910229", {u8"AZ3录音带-02", DA15090910229, 4, 1765}},
        {"15090910230", {u8"AZ3录音带-03", DA15090910230, 4, 1765}},
        {"15090910231", {u8"AZ3录音带-04", DA15090910231, 4, 1765}},
        {"15090910232", {u8"AZ3录音带-05", DA15090910232, 4, 1765}},
        {"15090910233", {u8"AZ3录音带-06", DA15090910233, 4, 1765}},
        {"15090910234", {u8"AZ3录音带-07", DA15090910234, 4, 1765}},
        {"15090910235", {u8"AZ3录音带-08", DA15090910235, 4, 1765}},
        {"15090910236", {u8"AZ3录音带-09", DA15090910236, 4, 1765}},
        {"15090910237", {u8"AZ3录音带-10", DA15090910237, 4, 1765}},
        {"15090910238", {u8"核电员工证件-1", DA15090910238, 1, 1000}},
        {"15090910239", {u8"员工日记", DA15090910239, 1, 1000}},
        {"15090910240", {u8"核电员工证件-2", DA15090910240, 1, 1000}},
        {"15090910241", {u8"总监日程表", DA15090910241, 4, 1765}},
        {"15090910242", {u8"罐装奶油", DA15090910242, 4, 1765}},
        {"15090910243", {u8"庭审记录", DA15090910243, 4, 1765}},
        {"15090910244", {u8"战车协同记录", DA15090910244, 4, 1765}},
        {"15090910245", {u8"飞行勋章", DA15090910245, 4, 1765}},
        {"15090910246", {u8"德穆兰档案", DA15090910246, 4, 1765}},
        {"15090910247", {u8"事故调查报告", DA15090910247, 4, 1765}},
        {"15090910248", {u8"封存录像", DA15090910248, 4, 1765}},
        {"15090910249", {u8"费利克斯档案", DA15090910249, 4, 1765}},
        {"15090910250", {u8"实验申请报告", DA15090910250, 4, 1765}},
        {"15090910252", {u8"费利克斯信件", DA15090910252, 4, 1765}},
        {"15090910253", {u8"安全调查报告", DA15090910253, 4, 1765}},
        {"15090910254", {u8"集团公关守则", DA15090910254, 3, 1765}},
        {"15090910255", {u8"冲浪小助手", DA15090910255, 4, 1765}},
        {"15090910256", {u8"处罚决定书", DA15090910256, 4, 1765}},
        {"15090910257", {u8"神秘纸条", DA15090910257, 4, 1765}},
        {"15090910258", {u8"打窝日志", DA15090910258, 3, 1765}},
        {"15090910259", {u8"旧怀表", DA15090910259, 4, 1765}},
        {"15090910260", {u8"哈夫克搬迁通牒", DA15090910260, 3, 1765}},
        {"15090910261", {u8"手作笨弩", DA15090910261, 4, 1765}},
        {"15090910262", {u8"狩猎笔记残页", DA15090910262, 4, 1765}},
        {"15090910263", {u8"食品补给包", DA15090910263, 4, 1765}},
        {"15090910264", {u8"手写曲谱", DA15090910264, 4, 1765}},
        {"15090910265", {u8"乌姆河之家日程表", DA15090910265, 4, 1765}},
        {"15090910266", {u8"褪色相片", DA15090910266, 3, 1765}},
        {"15090910267", {u8"孤儿档案", DA15090910267, 3, 1765}},
        {"15090910268", {u8"家族怀表", DA15090910268, 5, 1765}},
        {"15090910269", {u8"卫队旗帜", NULL, 4, 1765}},
        {"15090910270", {u8"委任状", DA15090910270, 4, 1765}},
        {"15090910271", {u8"黑潮面具", DA15090910271, 5, 50000}},
        {"15090910272", {u8"破碎面具", DA15090910272, 5, 1765}},
        {"15090910273", {u8"赛伊德的留言", DA15090910273, 5, 1765}},
        {"15090910274", {u8"难民营补充物资清单", DA15090910274, 4, 1765}},
        {"15090910275", {u8"病历本", DA15090910275, 4, 1765}},
        {"15090910276", {u8"新鲜的苹果", DA15090910276, 4, 1765}},
        {"15090910277", {u8"蜂医的魔术书", DA15090910277, 4, 1765}},
        {"15090910278", {u8"通讯申请单", DA15090910278, 4, 1765}},
        {"15090910279", {u8"追爱计划书", DA15090910279, 4, 1765}},
        {"15090910280", {u8"晚宴邀请函", DA15090910280, 4, 1765}},
        {"15090910281", {u8"雷斯的特别菜单", DA15090910281, 4, 1765}},
        {"15090910282", {u8"AZ3防火墙日志", DA15090910282, 4, 1765}},
        {"15090910283", {u8"未爆弹", DA15090910283, 4, 1765}},
        {"15090910284", {u8"被涂抹的笔记本", DA15090910284, 4, 1765}},
        {"15090910288", {u8"四叶的运动相机", DA15090910288, 5, 1765}},
        {"15090910289", {u8"乌姆河帆船赛通告", DA15090910289, 4, 1765}},
        {"15090910290", {u8"十年前的冠军船残章", DA15090910290, 5, 1765}},
        {"15090910291", {u8"翼型龙骨设计图", DA15090910291, 4, 1765}},
        {"15090910292", {u8"阿萨拉之星帆船赛冠军奖章", DA15090910292, 5, 1765}},
        {"15090910293", {u8"黑市脑机交易单", DA15090910293, 4, 1765}},
        {"15090910294", {u8"患者医疗记录", DA15090910294, 4, 1765}},
        {"15090910295", {u8"药物采购单", DA15090910295, 4, 1765}},
        {"15090910296", {u8"破碎药物样本", DA15090910296, 4, 1765}},
        {"15090910297", {u8"亚尼日记-1", DA15090910297, 4, 1765}},
        {"15090910298", {u8"亚尼日记-2", DA15090910298, 4, 1765}},
        {"15090910299", {u8"哈夫克证件", DA15090910299, 4, 1765}},
        {"15090910300", {u8"钟表匠档案", DA15090910300, 4, 1765}},
        {"15090910301", {u8"自制防护面罩", DA15090910301, 4, 1765}},
        {"15090910302", {u8"钟表匠作战日志-1", DA15090910302, 4, 1765}},
        {"15090910303", {u8"亚尼日记-3", DA15090910303, 4, 1765}},
        {"15090910304", {u8"声波定位装置", DA15090910304, 4, 50000}},
        {"15090910305", {u8"钟表匠作战日志-2", DA15090910305, 4, 1765}},
        {"15090910306", {u8"罗米修斯的手写信", DA15090910306, 4, 1765}},
        {"15090910307", {u8"钟表匠作战日志-3", DA15090910307, 4, 1765}},
        {"15090910308", {u8"作战录像带", DA15090910308, 4, 1765}},
        {"15090910309", {u8"完整药物样本", DA15090910309, 4, 1765}},
        {"15090910310", {u8"加密信件", DA15090910310, 4, 1765}},
        {"15090910311", {u8"阿尔诺的治疗方案", DA15090910311, 4, 100000}},
        {"15090910312", {u8"实验脑机芯片", DA15090910312, 4, 1765}},
        {"15090910313", {u8"亚尼的匕首", DA15090910313, 4, 1765}},
        {"15090910314", {u8"怪异合照", DA15090910314, 4, 1765}},
        {"15090910315", {u8"手工吊坠", DA15090910315, 4, 1765}},
        {"15090910316", {u8"旧风铃", DA15090910316, 4, 1765}},
        {"15090910317", {u8"传统烤肉菜单", DA15090910317, 4, 1765}},
        {"15090910318", {u8"私人菜谱", DA15090910318, 4, 1765}},
        {"15090910319", {u8"阿萨拉改良菜", DA15090910319, 4, 1765}},
        {"15090910320", {u8"打开的牛肉罐头", DA15090910320, 4, 1765}},
        {"15090910321", {u8"阿萨拉特色调料", DA15090910321, 4, 1765}},
        {"15090910322", {u8"试吃份馅饼", DA15090910322, 4, 1765}},
        {"15090910323", {u8"餐厅留言簿", DA15090910323, 4, 1765}},
        {"15090910324", {u8"搏击宣传单", DA15090910324, 4, 1765}},
        {"15090910325", {u8"空药瓶", DA15090910325, 4, 1765}},
        {"15090910326", {u8"可疑收据", DA15090910326, 4, 1765}},
        {"15090910327", {u8"008运行日志-1", DA15090910327, 4, 1765}},
        {"15090910328", {u8"008运行日志-2", DA15090910328, 4, 1765}},
        {"15090910329", {u8"加密设备", DA15090910329, 4, 50000}},
        {"15090910330", {u8"微型炸弹", DA15090910330, 4, 1765}},
        {"15090910331", {u8"神秘留言", DA15090910331, 4, 1765}},
        {"15090910332", {u8"冠军扳指", DA15090910332, 4, 1765}},
        {"15090990001", {u8"遗落的英雄头盔", DA15090990001, 4, 999}},
        {"15090990002", {u8"遗落的英雄护甲", DA15090990002, 4, 999}},
        {"15090990003", {u8"遗落的步枪握把", DA15090990003, 3, 999}},
        {"15090990004", {u8"遗落的步枪枪口", DA15090990004, 3, 999}},
        {"15090990005", {u8"遗落的步枪弹匣", DA15090990005, 3, 999}},
        {"15090990006", {u8"遗落的步枪后握把", DA15090990006, 3, 999}},
        {"15090990007", {u8"遗落的步枪枪托", DA15090990007, 3, 999}},
        {"15090990008", {u8"遗落的步枪枪管", DA15090990008, 3, 999}},
        {"15090990009", {u8"遗落的步枪准镜", DA15090990009, 3, 999}},
        {"15090990010", {u8"遗落的英雄胸挂", DA15090990010, 4, 999}},
        {"15090990011", {u8"遗落的英雄背包", DA15090990011, 4, 999}},
        {"15090990012", {u8"生活物资-食品", DA15090990012, 3, 999}},
        {"15090990013", {u8"生活物资-药品", DA15090990013, 3, 999}},
        {"15090990014", {u8"生活物资-水", DA15090990014, 3, 999}},
        {"15090990015", {u8"阿萨拉战士的遗言", DA15090990015, 1, 999}},
        {"15090990017", {u8"遗落的燃烧瓶", DA15090990017, 3, 600}},
        {"15090990018", {u8"遗落的饰章", DA15090990018, 3, 600}},
        {"15090990019", {u8"遗落的挂坠", DA15090990019, 3, 600}},
        {"15090990020", {u8"特制聚变供能单元", DA15090990020, 3, 600}},
        {"15090990021", {u8"特制信息终端", DA15090990021, 3, 600}},
        {"15090990022", {u8"特制火箭燃料", DA15090990022, 3, 600}},
        {"15090990023", {u8"老乔的钓点手记残页", DA15090990023, 1, 999}},
        {"15100040001", {u8"藏宝图1号", NULL, 2, 1}},
        {"15100040002", {u8"藏宝图2号", DA15100040002, 2, 1}},
        {"15100040003", {u8"藏宝图3号", DA15100040003, 2, 1}},
        {"15100040004", {u8"藏宝图4号", DA15100040004, 2, 1}},
        {"15100040005", {u8"藏宝图5号", DA15100040005, 2, 1}},
        {"15110010001", {u8"阿萨拉卫队档案袋", DA15110010001, 3, 8000}},
        {"15110010002", {u8"三角洲档案袋", DA15110010002, 3, 8000}},
        {"15110010003", {u8"阿萨拉卫队暴徒：雷斯", DA15110010003, 4, 15000}},
        {"15110010004", {u8"哈夫克机密档案", NULL, 4, 1000}},
        {"15110010005", {u8"阿萨拉卫队机密档案", NULL, 4, 1000}},
        {"15110400001", {u8"青铜身份牌", NULL, 3, 1500}},
        {"15110400002", {u8"白银身份牌", NULL, 3, 1500}},
        {"15110400003", {u8"黄金身份牌", NULL, 3, 1500}},
        {"15110400004", {u8"铂金身份牌", NULL, 3, 1500}},
        {"15110400005", {u8"钻石身份牌", NULL, 3, 1500}},
        {"15110400006", {u8"黑鹰身份牌", NULL, 3, 1500}},
        {"15110400007", {u8"巅峰身份牌", NULL, 3, 1500}},
        {"15110400010", {u8"赤枭信物", DA15110400010, 5, 100000}},
        {"15110400011", {u8"赤枭火箭卫兵信物", DA15110400011, 3, 1500}},
        {"15110400012", {u8"赤枭喷火卫兵信物", DA15110400012, 3, 1500}},
        {"15110400013", {u8"阿娜伊斯·德穆兰的身份牌", DA15110400013, 5, 100000}},
        {"15110400014", {u8"阿托斯·利尔的身份牌", DA15110400014, 3, 1500}},
        {"15110400015", {u8"阿拉米斯·奥格伊的身份牌", DA15110400015, 3, 1500}},
        {"15110400050", {u8"烽火挑战初级身份牌", DA15110400050, 3, 50000}},
        {"15110400051", {u8"烽火挑战中级身份牌", DA15110400051, 3, 100000}},
        {"15110400052", {u8"烽火挑战高级身份牌", DA15110400052, 3, 150000}},
        {"15200000001", {u8"商业机密", DA15200000001, 4, 1062}},
        {"15200000002", {u8"M100D超算芯片", DA15200000002, 4, 1765}},
        {"15200000003", {u8"大卫日记：第1页", DA15200000003, 4, 1765}},
        {"15200000004", {u8"大卫日记：第2页", DA15200000004, 4, 1765}},
        {"15200000005", {u8"大卫日记：第3页", DA15200000005, 4, 1765}},
        {"15200000006", {u8"大卫日记：第4页", DA15200000006, 4, 1765}},
        {"15200000007", {u8"大卫日记：第5页", DA15200000007, 4, 1765}},
        {"15200000008", {u8"大卫日记：第6页", DA15200000008, 4, 1765}},
        {"15200000009", {u8"大卫日记：第7页", DA15200000009, 4, 1765}},
        {"15200000010", {u8"大卫房间钥匙", DA15200000010, 5, 1765}},
        {"15200000011", {u8"损坏的大卫房间钥匙", DA15200000011, 2, 1765}},
        {"15200000012", {u8"诺翁芯片原料盒", DA15200000012, 2, 1765}},
        {"15200000013", {u8"诺翁芯片", DA15200000013, 2, 1765}},
        {"15200000014", {u8"行程单", DA15200000014, 2, 1765}},
        {"15200000015", {u8"行程单-2", DA15200000015, 2, 1765}},
        {"15200000016", {u8"行程单-3", DA15200000016, 2, 1765}},
        {"15200000017", {u8"行程单-4", DA15200000017, 2, 1765}},
        {"15200000018", {u8"行程单-5", DA15200000018, 2, 1765}},
        {"15200000019", {u8"“风暴使者”的指挥手令", DA15200000019, 4, 1500}},
        {"15200000020", {u8"“炎翼”的指挥手令", DA15200000020, 4, 1500}},
        {"15200000021", {u8"“红乌鸦”的指挥手令", DA15200000021, 4, 1500}},
        {"15200000022", {u8"“远山猎人”的指挥手令", DA15200000022, 4, 1500}},
        {"15200000023", {u8"“雷霆”的指挥手令", DA15200000023, 4, 1500}},
        {"15200000024", {u8"“红堡垒”的指挥手令", DA15200000024, 4, 1500}},
        {"15200000025", {u8"“铁雨”的指挥手令", DA15200000025, 4, 1500}},
        {"15200000026", {u8"“火眼”的指挥手令", DA15200000026, 4, 1500}},
        {"15200000027", {u8"银鹭八宝粥", DA15200000027, 2, 2500}},
        {"15200000028", {u8"银鹭八宝粥（一等奖）", DA15200000028, 4, 10000}},
        {"15200000029", {u8"银鹭八宝粥（特等奖）", DA15200000029, 5, 50000}},
        {"15200000031", {u8"脑机relink医疗报告", DA15200000031, 5, 143165}},
        {"15200000032", {u8"心灵感应.魔方", DA15200000032, 5, 66751}},
        {"15200000033", {u8"圣诞娃娃", DA15200000033, 5, 0}},
        {"15200000034", {u8"乙巳玄武", DA15200000034, 6, 1000000}},
        {"15200000035", {u8"新春集换卡包", DA15200000035, 5, 2025}},
        {"15200000036", {u8"哈夫克雇员证件", DA15200000036, 3, 2000}},
        {"15200000037", {u8"阿萨拉部族信物", DA15200000037, 3, 2000}},
        {"15200000038", {u8"激光测绘仪", DA15200000038, 5, 10000}},
        {"15200000039", {u8"袖珍密码盒", DA15200000039, 3, 10000}},
        {"15200000040", {u8"军用水壶", DA15200000040, 1, 10000}},
        {"15200000041", {u8"蛟龙机密档案", DA15200000041, 4, 2025}},
        {"15200000042", {u8"声呐定位器", DA15200000042, 4, 2025}},
        {"15200000043", {u8"新春红包", DA15200000043, 5, 6666}},
        {"15200000044", {u8"OLIGHT WARRIOR 3S联名手电", DA15200000044, 4, 26792}},
        {"15200000045", {u8"\"密涅瓦\"U盘", DA15200000045, 4, 0}},
        {"15200000046", {u8"外星人笔电", DA15200000046, 5, 0}},
        {"15200000047", {u8"脑机新特药", DA15200000047, 5, 1500}},
        {"15200000048", {u8"麦小蛋", DA15200000048, 5, 100000}},
        {"15200000049", {u8"炫彩麦小蛋", DA15200000049, 7, 588888}},
        {"15200000050", {u8"夜视仪电池", DA15200000050, 3, 2000}},
        {"15200000051", {u8"阿萨拉勋章", DA15200000051, 3, 2000}},
        {"15200000052", {u8"邀请函", DA15200000052, 3, 2000}},
        {"15200000053", {u8"好吃的粽子", DA15200000053, 4, 20000}},
        {"15200000054", {u8"会员卡", DA15200000054, 3, 8000}},
        {"15200000055", {u8"军事行动照片", DA15200000055, 4, 8000}},
        {"15200000056", {u8"小猫饰品", DA15200000056, 5, 66666}},
        {"15200000057", {u8"丸辣", DA15200000057, 5, 66666}},
        {"15200000058", {u8"幸运木雕", DA15200000058, 6, 1}},
        {"15200000059", {u8"吴彦祖之镜", DA15200000059, 6, 200000}},
        {"15200000060", {u8"鎏金卡牌", DA15200000060, 6, 208197}},
        {"15200000061", {u8"鳄鱼血样", DA15200000061, 4, 8000}},
        {"15200000062", {u8"粗糙的粽子", DA15200000062, 2, 2000}},
        {"15200000063", {u8"普通的粽子", DA15200000063, 3, 8000}},
        {"15200000064", {u8"精品的粽子", DA15200000064, 5, 50000}},
        {"15200000065", {u8"零号大坝藏宝图1号", DA15200000065, 5, 18888}},
        {"15200000066", {u8"长弓溪谷藏宝图1号", DA15200000066, 5, 18888}},
        {"15200000067", {u8"巴克什藏宝图1号", DA15200000067, 5, 18888}},
        {"15200000068", {u8"克小圈", DA15200000068, 5, 100000}},
        {"15200000069", {u8"炫彩克小圈", DA15200000069, 7, 588888}},
        {"15200000070", {u8"手办-阿米娅", DA15200000070, 5, 100000}},
        {"15200000071", {u8"手办-阿米娅（近卫）", DA15200000071, 6, 588888}},
        {"15200000072", {u8"至纯源石", DA15200000072, 6, 228888}},
        {"15200000073", {u8"源石碎片", DA15200000073, 3, 500}},
        {"15200000074", {u8"情报凭证", DA15200000074, 4, 18536}},
        {"15200000075", {u8"明日方舟OST1", DA15200000075, 5, 66666}},
        {"15200000079", {u8"零号大坝藏宝图2号", DA15200000079, 5, 18888}},
        {"15200000080", {u8"零号大坝藏宝图3号", DA15200000080, 5, 18888}},
        {"15200000081", {u8"零号大坝藏宝图4号", DA15200000081, 5, 18888}},
        {"15200000082", {u8"零号大坝藏宝图5号", DA15200000082, 5, 18888}},
        {"15200000083", {u8"零号大坝藏宝图6号", DA15200000083, 5, 18888}},
        {"15200000084", {u8"零号大坝藏宝图7号", DA15200000084, 5, 18888}},
        {"15200000085", {u8"零号大坝藏宝图8号", DA15200000085, 5, 18888}},
        {"15200000086", {u8"零号大坝藏宝图9号", DA15200000086, 5, 18888}},
        {"15200000087", {u8"零号大坝藏宝图10号", DA15200000087, 5, 18888}},
        {"15200000088", {u8"零号大坝藏宝图11号", DA15200000088, 5, 18888}},
        {"15200000089", {u8"零号大坝藏宝图12号", DA15200000089, 5, 18888}},
        {"15200000090", {u8"长弓溪谷藏宝图2号", DA15200000090, 5, 18888}},
        {"15200000091", {u8"长弓溪谷藏宝图3号", DA15200000091, 5, 18888}},
        {"15200000092", {u8"长弓溪谷藏宝图4号", DA15200000092, 5, 18888}},
        {"15200000093", {u8"长弓溪谷藏宝图5号", DA15200000093, 5, 18888}},
        {"15200000094", {u8"长弓溪谷藏宝图6号", DA15200000094, 5, 18888}},
        {"15200000095", {u8"长弓溪谷藏宝图7号", DA15200000095, 5, 18888}},
        {"15200000096", {u8"长弓溪谷藏宝图8号", DA15200000096, 5, 18888}},
        {"15200000097", {u8"长弓溪谷藏宝图9号", DA15200000097, 5, 18888}},
        {"15200000098", {u8"长弓溪谷藏宝图10号", DA15200000098, 5, 18888}},
        {"15200000099", {u8"长弓溪谷藏宝图11号", DA15200000099, 5, 18888}},
        {"15200000100", {u8"长弓溪谷藏宝图12号", DA15200000100, 5, 18888}},
        {"15200000101", {u8"巴克什藏宝图2号", DA15200000101, 5, 18888}},
        {"15200000102", {u8"巴克什藏宝图3号", DA15200000102, 5, 18888}},
        {"15200000103", {u8"巴克什藏宝图4号", DA15200000103, 5, 18888}},
        {"15200000104", {u8"巴克什藏宝图5号", DA15200000104, 5, 18888}},
        {"15200000105", {u8"巴克什藏宝图6号", DA15200000105, 5, 18888}},
        {"15200000106", {u8"巴克什藏宝图7号", DA15200000106, 5, 18888}},
        {"15200000107", {u8"巴克什藏宝图8号", DA15200000107, 5, 18888}},
        {"15200000108", {u8"巴克什藏宝图9号", DA15200000108, 5, 18888}},
        {"15200000109", {u8"巴克什藏宝图10号", DA15200000109, 5, 18888}},
        {"15200000110", {u8"巴克什藏宝图11号", DA15200000110, 5, 18888}},
        {"15200000111", {u8"巴克什藏宝图12号", DA15200000111, 5, 18888}},
        {"15200000112", {u8"藏宝图线索", DA15200000112, 4, 10000}},
        {"15200000113", {u8"周年庆邀请函", DA15200000113, 4, 8888}},
        {"15200000114", {u8"兰小登", DA15200000114, 5, 100000}},
        {"15200000115", {u8"炫彩兰小登", DA15200000115, 7, 588888}},
        {"15200000116", {u8"银鹭八宝粥", DA15200000116, 5, 8888}},
        {"15200000117", {u8"[Term#Term_10005_Name]狼", DA15200000117, 6, 288888}},
        {"15200000118", {u8"格赫罗斯的审判", DA15200000118, 5, 67521}},
        {"15200000119", {u8"三角洲圣经手机【周年庆】", DA15200000119, 5, 8888}},
        {"15200000120", {u8"SHE3-藏宝图-航天", DA15200000120, 5, 8888}},
        {"15200000121", {u8"SHE3-藏宝图-巴克什", DA15200000121, 5, 8888}},
        {"15200000122", {u8"SHE3-藏宝图-大坝", DA15200000122, 5, 8888}},
        {"15200000123", {u8"黄金鸟窝", DA15200000123, 6, 2025926}},
        {"15200000124", {u8"黄金鸟蛋", DA15200000124, 6, 288888}},
        {"15200000125", {u8"炫彩鸟蛋", DA15200000125, 7, 588888}},
        {"15200000126", {u8"奇怪的蛋", DA15200000126, 4, 28888}},
        {"15200000127", {u8"巨兽机甲模型", DA15200000127, 6, 588888}},
        {"15200000128", {u8"AZ_5 样品", DA15200000128, 6, 28888}},
        {"15200000129", {u8"《逆战：未来》OST光碟", DA15200000129, 5, 66666}},
        {"15200000130", {u8"拉小宅", DA15200000130, 5, 100000}},
        {"15200000131", {u8"炫彩拉小宅", DA15200000131, 7, 588888}},
        {"15200000132", {u8"手办-裸蛇", DA15200000132, 6, 288888}},
        {"15200000133", {u8"手办-夏娃", DA15200000133, 6, 288888}},
        {"15200000134", {u8"好粥道-莲子玉米粥", DA15200000134, 2, 3000}},
        {"15200000135", {u8"阿萨拉平安果", DA15200000135, 4, 12888}},
        {"15200000136", {u8"脑机2.0-荷鲁斯之眼护符", DA15200000136, 5, 28888}},
        {"15200000137", {u8"烽火世界杯纪念奖杯", DA15200000137, 6, 2025921}},
        {"15200000138", {u8"好粥道-薏米红豆粥", DA15200000138, 2, 3000}},
        {"15200000139", {u8"好粥道-紫薯紫米粥", DA15200000139, 3, 10000}},
        {"15200000140", {u8"好粥道-黑米粥", DA15200000140, 4, 20000}},
        {"15200000141", {u8"好粥道-椰奶燕麦粥", DA15200000141, 5, 66666}},
        {"15200000142", {u8"阿萨拉优品平安果", DA15200000142, 5, 38888}},
        {"15200000143", {u8"阿萨拉极品平安果", DA15200000143, 6, 128888}},
        {"15200000144", {u8"渡鸦的录音数据-1", DA15200000144, 6, 198765}},
        {"15200000145", {u8"渡鸦的录音数据-2", DA15200000145, 5, 67891}},
        {"15200000146", {u8"渡鸦的录音数据-3", DA15200000146, 5, 67891}},
        {"15200000147", {u8"渡鸦的录音数据-4", DA15200000147, 5, 67891}},
        {"15200000148", {u8"渡鸦的录音数据-5", DA15200000148, 4, 23456}},
        {"15200000149", {u8"渡鸦的录音数据-6", DA15200000149, 4, 23456}},
        {"15200000150", {u8"渡鸦的密信", DA15200000150, 4, 25000}},
        {"15200000151", {u8"幸运圆蛋", DA15200000151, 5, 66666}},
        {"15200000152", {u8"马上起飞", DA15200000152, 6, 1000000}},
        {"15200000153", {u8"马上转运", DA15200000153, 6, 1000000}},
        {"15200000154", {u8"金玫瑰", DA15200000154, 5, 66666}},
        {"15200000155", {u8"威小龙", DA15200000155, 5, 100000}},
        {"15200000156", {u8"炫彩威小龙", DA15200000156, 7, 588888}},
        {"15200000157", {u8"赤小枭", DA15200000157, 5, 100000}},
        {"15200000158", {u8"手弩赤小枭", DA15200000158, 6, 588888}},
        {"15200000159", {u8"六套福袋", DA15200000159, 6, 588888}},
        {"15200000160", {u8"新春红包2.0", DA15200000160, 5, 66666}},
        {"15200000161", {u8"新春红包2.0（一叠）", DA15200000161, 5, 66666}},
        {"15200000162", {u8"好运爆红烟花", DA15200000162, 5, 8888}},
        {"15200000163", {u8"小河鲤", DA15200000163, 3, 18888}},
        {"15200000164", {u8"大肥鲤", DA15200000164, 4, 38888}},
        {"15200000165", {u8"黄金鲤", DA15200000165, 5, 88888}},
        {"15200000166", {u8"红鲤王", DA15200000166, 6, 288888}},
        {"15200000167", {u8"乌小蛋", DA15200000167, 5, 100000}},
        {"15200000168", {u8"炫彩乌小蛋", DA15200000168, 7, 588888}},
        {"15200000171", {u8"肯小桶", DA15200000171, 6, 288888}},
        {"15200000174", {u8"待破译的大红砖", DA15200000174, 5, 666666}},
        {"15200000175", {u8"阿萨拉制式勋章", DA15200000175, 6, 430000}},
        {"15200000176", {u8"哈夫克制式勋章", DA15200000176, 6, 430000}},
        {"15200000177", {u8"G.T.I.制式勋章", DA15200000177, 6, 430000}},
        {"15200000178", {u8"阿萨拉赤忱勋章", DA15200000178, 6, 514000}},
        {"15200000179", {u8"哈夫克精英勋章", DA15200000179, 6, 514000}},
        {"15200000180", {u8"G.T.I.勇气勋章", DA15200000180, 6, 514000}},
        {"15200000181", {u8"安保物资凭证", DA15200000181, 5, 8888}},
        {"15200000182", {u8"辐射探测器", NULL, 5, 20000}},
        {"15200000183", {u8"足球", DA15200000183, 4, 8888}},
        {"15200000184", {u8"黄金足球", DA15200000184, 5, 158888}},
        {"15200000185", {u8"炫彩足球", DA15200000185, 7, 588888}},
        {"15200000186", {u8"羊名立万", DA15200000186, 6, 588888}},
        {"15200000187", {u8"红辣椒", DA15200000187, 6, 200000}},
        {"15200000188", {u8"金色花生", DA15200000188, 5, 60000}},
        {"15200000189", {u8"“六”级弹", DA15200000189, 6, 666666}},
        {"15200000190", {u8"AZ3密钥", DA15200000190, 3, 5000}},
        {"15200000191", {u8"AZ3密钥", DA15200000191, 4, 10000}},
        {"15200000192", {u8"AZ3密钥", DA15200000192, 5, 15000}},
        {"15200000193", {u8"AZ3密钥", DA15200000193, 6, 20000}},
        {"15200000194", {u8"粽子", DA15200000194, 3, 8000}},
        {"15200000195", {u8"“永远的下半场”", DA15200000195, 5, 158888}},
        {"15200000196", {u8"露小娜", DA15200000196, 5, 100000}},
        {"15200000197", {u8"炫彩露小娜", DA15200000197, 7, 588888}},
        {"15200000198", {u8"A包", DA15200000198, 5, 0}},
        {"15200000200", {u8"手办：守夜人", DA15200000200, 6, 288888}},
        {"15200000201", {u8"无人机", DA15200000201, 6, 288888}},
        {"15200000205", {u8"白里出红瓶", DA15200000205, 6, 888888}},
        {"15200000206", {u8"岁岁鸭", DA15200000206, 6, 588888}},
        {"15200000207", {u8"得吃鸡缸杯", DA15200000207, 6, 188888}},
        {"15200000208", {u8"瓷器碎片", NULL, 4, 0}},
        {"15200000209", {u8"炫迈无糖口香糖", DA15200000209, 5, 66666}},
        {"15200000212", {u8"轻松搞定", DA15200000212, 4, 20000}},
        {"15200000213", {u8"Absolute Cinema", DA15200000213, 6, 388888}},
        {"15200000217", {u8"跑酷大师的留言纸条", DA15200000217, 6, 1000}},
        {"15200000218", {u8"零号大坝藏宝图1号", DA15200000218, 5, 18888}},
        {"15200000219", {u8"零号大坝藏宝图2号", DA15200000219, 5, 18888}},
        {"15200000220", {u8"零号大坝藏宝图3号", DA15200000220, 5, 18888}},
        {"15200000221", {u8"零号大坝藏宝图4号", DA15200000221, 5, 18888}},
        {"15200000222", {u8"零号大坝藏宝图5号", DA15200000222, 5, 18888}},
        {"15200000223", {u8"零号大坝藏宝图6号", DA15200000223, 5, 18888}},
        {"15200000224", {u8"零号大坝藏宝图7号", DA15200000224, 5, 18888}},
        {"15200000225", {u8"零号大坝藏宝图9号", DA15200000225, 5, 18888}},
        {"15200000226", {u8"零号大坝藏宝图10号", DA15200000226, 5, 18888}},
        {"15200000227", {u8"零号大坝藏宝图11号", DA15200000227, 5, 18888}},
        {"15200000228", {u8"零号大坝藏宝图8号", DA15200000228, 5, 18888}},
        {"15200000229", {u8"零号大坝藏宝图8号", DA15200000229, 5, 18888}},
        {"15200000230", {u8"长弓溪谷藏宝图1号", DA15200000230, 5, 18888}},
        {"15200000231", {u8"长弓溪谷藏宝图2号", DA15200000231, 5, 18888}},
        {"15200000232", {u8"长弓溪谷藏宝图3号", DA15200000232, 5, 18888}},
        {"15200000233", {u8"长弓溪谷藏宝图4号", DA15200000233, 5, 18888}},
        {"15200000234", {u8"长弓溪谷藏宝图5号", DA15200000234, 5, 18888}},
        {"15200000235", {u8"长弓溪谷藏宝图6号", DA15200000235, 5, 18888}},
        {"15200000236", {u8"长弓溪谷藏宝图7号", DA15200000236, 5, 18888}},
        {"15200000237", {u8"长弓溪谷藏宝图9号", DA15200000237, 5, 18888}},
        {"15200000238", {u8"长弓溪谷藏宝图10号", DA15200000238, 5, 18888}},
        {"15200000239", {u8"长弓溪谷藏宝图11号", DA15200000239, 5, 18888}},
        {"15200000240", {u8"长弓溪谷藏宝图8号", DA15200000240, 5, 18888}},
        {"15200000241", {u8"长弓溪谷藏宝图8号", DA15200000241, 5, 18888}},
        {"15200000242", {u8"巴克什藏宝图1号", DA15200000242, 5, 18888}},
        {"15200000243", {u8"巴克什藏宝图2号", DA15200000243, 5, 18888}},
        {"15200000244", {u8"巴克什藏宝图3号", DA15200000244, 5, 18888}},
        {"15200000245", {u8"巴克什藏宝图4号", DA15200000245, 5, 18888}},
        {"15200000246", {u8"巴克什藏宝图5号", DA15200000246, 5, 18888}},
        {"15200000247", {u8"巴克什藏宝图6号", DA15200000247, 5, 18888}},
        {"15200000248", {u8"巴克什藏宝图7号", DA15200000248, 5, 18888}},
        {"15200000249", {u8"巴克什藏宝图9号", DA15200000249, 5, 18888}},
        {"15200000250", {u8"巴克什藏宝图10号", DA15200000250, 5, 18888}},
        {"15200000251", {u8"巴克什藏宝图11号", DA15200000251, 5, 18888}},
        {"15200000252", {u8"巴克什藏宝图8号", DA15200000252, 5, 18888}},
        {"15200000253", {u8"巴克什藏宝图8号", DA15200000253, 5, 18888}},
        {"15200000254", {u8"AZ3藏宝图1号", DA15200000254, 5, 18888}},
        {"15200000255", {u8"AZ3藏宝图2号", DA15200000255, 5, 18888}},
        {"15200000256", {u8"AZ3藏宝图3号", DA15200000256, 5, 18888}},
        {"15200000257", {u8"AZ3藏宝图4号", DA15200000257, 5, 18888}},
        {"15200000258", {u8"AZ3藏宝图5号", DA15200000258, 5, 18888}},
        {"15200000259", {u8"AZ3藏宝图6号", DA15200000259, 5, 18888}},
        {"15200000260", {u8"AZ3藏宝图7号", DA15200000260, 5, 18888}},
        {"15200000261", {u8"AZ3藏宝图9号", DA15200000261, 5, 18888}},
        {"15200000262", {u8"AZ3藏宝图10号", DA15200000262, 5, 18888}},
        {"15200000263", {u8"AZ3藏宝图11号", DA15200000263, 5, 18888}},
        {"15200000264", {u8"AZ3藏宝图8号", DA15200000264, 5, 18888}},
        {"15200000265", {u8"AZ3藏宝图8号", DA15200000265, 5, 18888}},
        {"15200000266", {u8"航天基地藏宝图1号", DA15200000266, 5, 18888}},
        {"15200000267", {u8"航天基地藏宝图2号", DA15200000267, 5, 18888}},
        {"15200000268", {u8"航天基地藏宝图3号", DA15200000268, 5, 18888}},
        {"15200000269", {u8"航天基地藏宝图4号", DA15200000269, 5, 18888}},
        {"15200000270", {u8"航天基地藏宝图5号", DA15200000270, 5, 18888}},
        {"15200000271", {u8"航天基地藏宝图6号", DA15200000271, 5, 18888}},
        {"15200000272", {u8"航天基地藏宝图7号", DA15200000272, 5, 18888}},
        {"15200000273", {u8"航天基地藏宝图9号", DA15200000273, 5, 18888}},
        {"15200000274", {u8"航天基地藏宝图10号", DA15200000274, 5, 18888}},
        {"15200000275", {u8"航天基地藏宝图11号", DA15200000275, 5, 18888}},
        {"15200000276", {u8"航天基地藏宝图8号", DA15200000276, 5, 18888}},
        {"15200000277", {u8"航天基地藏宝图8号", DA15200000277, 5, 18888}},
        {"15200000278", {u8"破损的脑机", DA15200000278, 3, 5888}},
        {"15200000279", {u8"实验型AZ3密钥", DA15200000279, 6, 20000}},
        {"15200000280", {u8"《盛世天下》游戏光碟", DA15200000280, 5, 66666}},
        {"15200000281", {u8"花小蝶", DA15200000281, 5, 100000}},
        {"15200000282", {u8"炫彩花小蝶", DA15200000282, 7, 588888}},
        {"15200000283", {u8"德小兰", DA15200000283, 6, 288888}},
        {"15200000284", {u8"灰鲭鲨模型", DA15200000284, 6, 288888}},
        {"15200000285", {u8"德小兰·灰鲭鲨模型", DA15200000285, 6, 688888}},
        {"15200000287", {u8"安全总监工卡", DA15200000287, 5, 250000}},
        {"15200000288", {u8"阿萨拉兔俑", DA15200000288, 6, 288888}},
        {"15200000291", {u8"纵横棋子兵", DA15200000291, 5, 100000}},
        {"15200000292", {u8"纵横棋子象", DA15200000292, 6, 688888}},
        {"15200000293", {u8"纵横棋子王", DA15200000293, 6, 688888}},
        {"15200000294", {u8"音乐盒鸟窝", DA15200000294, 6, 2026926}},
        {"15200000295", {u8"一根树枝", DA15200000295, 1, 924}},
        {"15200000296", {u8"可乐火箭", DA15200000296, 6, 888888}},
        {"15200000297", {u8"浮木", DA15200000297, 3, 8888}},
        {"15200000298", {u8"木雕", DA15200000298, 2, 8888}},
        {"15200000299", {u8"特饮材料包", DA15200000299, 4, 8888}},
        {"15200000300", {u8"阿萨拉的情报线索", DA15200000300, 4, 10000}},
        {"15200000301", {u8"摩托艇钥匙", DA15200000301, 6, 1500}},
        {"15200000302", {u8"民用版暗星燃料单元", DA15200000302, 5, 150000}},
        {"15200000303", {u8"紧急通行卡", DA15200000303, 5, 8888}},
        {"15200000304", {u8"“阿萨拉一号”", DA15200000304, 6, 1500000}},
        {"15200000320", {u8"巴克什阿萨拉1级挂坠", DA15200000320, 3, 8888}},
        {"15200000321", {u8"巴克什阿萨拉2级挂坠", DA15200000321, 4, 500000}},
        {"15200000322", {u8"巴克什阿萨拉3级挂坠", DA15200000322, 6, 1315555}},
        {"15200000323", {u8"巴克什哈夫克1级工卡", DA15200000323, 3, 8888}},
        {"15200000324", {u8"巴克什哈夫克2级工卡", DA15200000324, 4, 500000}},
        {"15200000325", {u8"巴克什哈夫克3级工卡", DA15200000325, 6, 1297477}},
        {"15200000326", {u8"阿萨拉炮手", DA15200000326, 6, 22027}},
        {"15200000335", {u8"脑机快递盒", DA15200000335, 5, 375000}},
        {"15200000336", {u8"阿萨拉的旗帜", DA15200000336, 5, 750000}},
        {"15200000337", {u8"裹好旗帜的旗杆", DA15200000337, 5, 750000}},
        {"15200000338", {u8"佐小娅", DA15200000338, 5, 100000}},
        {"15200000339", {u8"炫彩佐小娅", DA15200000339, 7, 588888}},
        {"15200000348", {u8"极品笑脸平安果", DA15200000348, 6, 128888}},
        {"15200000349", {u8"奇遇雪花平安果", DA15200000349, 6, 888}},
        {"15200000350", {u8"奇遇烟花平安果", DA15200000350, 6, 888}},
        {"15200000351", {u8"脑机快递盒", DA15200000351, 5, 750000}},
        {"15200000352", {u8"脑机快递盒", DA15200000352, 5, 1125000}},
        {"15200000353", {u8"阿萨拉的旗帜", DA15200000353, 5, 1500000}},
        {"15200000354", {u8"阿萨拉的旗帜", DA15200000354, 5, 2250000}},
        {"15200000355", {u8"裹好旗帜的旗杆", DA15200000355, 5, 1500000}},
        {"15200000356", {u8"裹好旗帜的旗杆", DA15200000356, 5, 2250000}},
        {"15200000357", {u8"阿萨拉平安果", DA15200000357, 4, 12888}},
        {"15200000358", {u8"阿萨拉优品平安果", DA15200000358, 5, 38888}},
        {"15200000359", {u8"阿萨拉极品平安果", DA15200000359, 6, 128888}},
        {"15209100001", {u8"炫彩阿萨拉牌-黑桃A", DA15209100001, 7, 50000}},
        {"15209100002", {u8"炫彩阿萨拉牌-红桃A", DA15209100002, 7, 50000}},
        {"15209100003", {u8"炫彩阿萨拉牌-梅花A", DA15209100003, 7, 50000}},
        {"15209100004", {u8"炫彩阿萨拉牌-方片A", DA15209100004, 7, 50000}},
        {"15209100005", {u8"炫彩阿萨拉牌-黑桃2", DA15209100005, 7, 50000}},
        {"15209100006", {u8"炫彩阿萨拉牌-红桃2", DA15209100006, 7, 50000}},
        {"15209100007", {u8"炫彩阿萨拉牌-梅花2", DA15209100007, 7, 50000}},
        {"15209100008", {u8"炫彩阿萨拉牌-方片2", DA15209100008, 7, 50000}},
        {"15209100009", {u8"炫彩阿萨拉牌-黑桃3", DA15209100009, 7, 50000}},
        {"15209100010", {u8"炫彩阿萨拉牌-红桃3", DA15209100010, 7, 50000}},
        {"15209100011", {u8"炫彩阿萨拉牌-梅花3", DA15209100011, 7, 50000}},
        {"15209100012", {u8"炫彩阿萨拉牌-方片3", DA15209100012, 7, 50000}},
        {"15209100013", {u8"炫彩阿萨拉牌-黑桃4", DA15209100013, 7, 50000}},
        {"15209100014", {u8"炫彩阿萨拉牌-红桃4", DA15209100014, 7, 50000}},
        {"15209100015", {u8"炫彩阿萨拉牌-梅花4", DA15209100015, 7, 50000}},
        {"15209100016", {u8"炫彩阿萨拉牌-方片4", DA15209100016, 7, 50000}},
        {"15209100017", {u8"炫彩阿萨拉牌-黑桃5", DA15209100017, 7, 50000}},
        {"15209100018", {u8"炫彩阿萨拉牌-红桃5", DA15209100018, 7, 50000}},
        {"15209100019", {u8"炫彩阿萨拉牌-梅花5", DA15209100019, 7, 50000}},
        {"15209100020", {u8"炫彩阿萨拉牌-方片5", DA15209100020, 7, 50000}},
        {"15209100021", {u8"炫彩阿萨拉牌-黑桃6", DA15209100021, 7, 50000}},
        {"15209100022", {u8"炫彩阿萨拉牌-红桃6", DA15209100022, 7, 50000}},
        {"15209100023", {u8"炫彩阿萨拉牌-梅花6", DA15209100023, 7, 50000}},
        {"15209100024", {u8"炫彩阿萨拉牌-方片6", DA15209100024, 7, 50000}},
        {"15209100025", {u8"炫彩阿萨拉牌-黑桃7", DA15209100025, 7, 50000}},
        {"15209100026", {u8"炫彩阿萨拉牌-红桃7", DA15209100026, 7, 50000}},
        {"15209100027", {u8"炫彩阿萨拉牌-梅花7", DA15209100027, 7, 50000}},
        {"15209100028", {u8"炫彩阿萨拉牌-方片7", DA15209100028, 7, 50000}},
        {"15209100029", {u8"炫彩阿萨拉牌-黑桃8", DA15209100029, 7, 50000}},
        {"15209100030", {u8"炫彩阿萨拉牌-红桃8", DA15209100030, 7, 50000}},
        {"15209100031", {u8"炫彩阿萨拉牌-梅花8", DA15209100031, 7, 50000}},
        {"15209100032", {u8"炫彩阿萨拉牌-方片8", DA15209100032, 7, 50000}},
        {"15209100033", {u8"炫彩阿萨拉牌-黑桃9", DA15209100033, 7, 50000}},
        {"15209100034", {u8"炫彩阿萨拉牌-红桃9", DA15209100034, 7, 50000}},
        {"15209100035", {u8"炫彩阿萨拉牌-梅花9", DA15209100035, 7, 50000}},
        {"15209100036", {u8"炫彩阿萨拉牌-方片9", DA15209100036, 7, 50000}},
        {"15209100037", {u8"炫彩阿萨拉牌-黑桃10", DA15209100037, 7, 50000}},
        {"15209100038", {u8"炫彩阿萨拉牌-红桃10", DA15209100038, 7, 50000}},
        {"15209100039", {u8"炫彩阿萨拉牌-梅花10", DA15209100039, 7, 50000}},
        {"15209100040", {u8"炫彩阿萨拉牌-方片10", DA15209100040, 7, 50000}},
        {"15209100041", {u8"炫彩阿萨拉牌-黑桃J", DA15209100041, 7, 50000}},
        {"15209100042", {u8"炫彩阿萨拉牌-红桃J", DA15209100042, 7, 50000}},
        {"15209100043", {u8"炫彩阿萨拉牌-梅花J", DA15209100043, 7, 50000}},
        {"15209100044", {u8"炫彩阿萨拉牌-方片J", DA15209100044, 7, 50000}},
        {"15209100045", {u8"炫彩阿萨拉牌-黑桃Q", DA15209100045, 7, 50000}},
        {"15209100046", {u8"炫彩阿萨拉牌-红桃Q", DA15209100046, 7, 50000}},
        {"15209100047", {u8"炫彩阿萨拉牌-梅花Q", DA15209100047, 7, 50000}},
        {"15209100048", {u8"炫彩阿萨拉牌-方片Q", DA15209100048, 7, 50000}},
        {"15209100049", {u8"炫彩阿萨拉牌-黑桃K", DA15209100049, 7, 50000}},
        {"15209100050", {u8"炫彩阿萨拉牌-红桃K", DA15209100050, 7, 50000}},
        {"15209100051", {u8"炫彩阿萨拉牌-梅花K", DA15209100051, 7, 50000}},
        {"15209100052", {u8"炫彩阿萨拉牌-方片K", DA15209100052, 7, 50000}},
        {"15209100053", {u8"炫彩阿萨拉牌-小王", DA15209100053, 7, 100000}},
        {"15209100054", {u8"炫彩阿萨拉牌-大王", DA15209100054, 7, 1000000}},
        {"15209100055", {u8"炫彩阿萨拉牌-牌盒", DA15209100055, 7, 188000}},
        {"15209215115", {u8"恩氏多鳍鱼", DA15209215115, 5, 4000}},
        {"15209222006", {u8"青鱼", DA15209222006, 2, 4000}},
        {"15209222007", {u8"条纹鲈", DA15209222007, 2, 4000}},
        {"15209222008", {u8"鲻鱼", DA15209222008, 2, 4000}},
        {"15209222009", {u8"梭鲈", DA15209222009, 2, 4000}},
        {"15209223006", {u8"青鱼", DA15209223006, 3, 4000}},
        {"15209223007", {u8"条纹鲈", DA15209223007, 3, 4000}},
        {"15209223008", {u8"鲻鱼", DA15209223008, 3, 4000}},
        {"15209223009", {u8"梭鲈", DA15209223009, 3, 4000}},
        {"15209223013", {u8"翘嘴鲌", DA15209223013, 3, 4000}},
        {"15209223014", {u8"长颈鹿鲶", DA15209223014, 3, 4000}},
        {"15209223101", {u8"罗非鱼", DA15209223101, 3, 4000}},
        {"15209224016", {u8"镜鲤", DA15209224016, 4, 4000}},
        {"15209224017", {u8"狗鱼", DA15209224017, 4, 4000}},
        {"15209224104", {u8"红尾鱼", DA15209224104, 4, 4000}},
        {"15209224111", {u8"短吻多鳍鱼", DA15209224111, 4, 4000}},
        {"15209225023", {u8"巨型褐鳟", DA15209225023, 5, 4000}},
        {"15209225026", {u8"虎鱼", DA15209225026, 5, 4000}},
        {"15209226022", {u8"铂金银龙鱼", DA15209226022, 6, 4000}},
        {"15209234019", {u8"北非胡子鲶", DA15209234019, 4, 4000}},
        {"15209234020", {u8"辐射石斑鱼", DA15209234020, 4, 4000}},
        {"15209234106", {u8"青鱼", DA15209234106, 4, 4000}},
        {"15209234107", {u8"条纹鲈", DA15209234107, 4, 4000}},
        {"15209234108", {u8"鲻鱼", DA15209234108, 4, 4000}},
        {"15209234109", {u8"梭鲈", DA15209234109, 4, 4000}},
        {"15209234113", {u8"翘嘴鲌", DA15209234113, 4, 4000}},
        {"15209234114", {u8"长颈鹿鲶", DA15209234114, 4, 4000}},
        {"15209235024", {u8"幼鲨", DA15209235024, 5, 4000}},
        {"15209235025", {u8"大西洋鲑", DA15209235025, 5, 4000}},
        {"15209235116", {u8"镜鲤", DA15209235116, 5, 4000}},
        {"15209235117", {u8"狗鱼", DA15209235117, 5, 4000}},
        {"15209235119", {u8"北非胡子鲶", DA15209235119, 5, 4000}},
        {"15209235120", {u8"辐射石斑鱼", DA15209235120, 5, 4000}},
        {"15209236027", {u8"大眼海鲢", DA15209236027, 6, 4000}},
        {"15209236122", {u8"铂金银龙鱼", DA15209236122, 6, 4000}},
        {"15209236123", {u8"巨型褐鳟", DA15209236123, 6, 4000}},
        {"15209236124", {u8"幼鲨", DA15209236124, 6, 4000}},
        {"15209236125", {u8"大西洋鲑", DA15209236125, 6, 4000}},
        {"15209236126", {u8"虎鱼", DA15209236126, 6, 4000}},
        {"15209236127", {u8"大眼海鲢", DA15209236127, 6, 4000}},
        {"15209311001", {u8"罗非鱼", DA15209311001, 1, 4000}},
        {"15209312001", {u8"罗非鱼", DA15209312001, 2, 4000}},
        {"15209312004", {u8"红尾鱼", DA15209312004, 2, 4000}},
        {"15209313004", {u8"红尾鱼", DA15209313004, 3, 4000}},
        {"15209313011", {u8"短吻多鳍鱼", DA15209313011, 3, 4000}},
        {"15209314015", {u8"恩氏多鳍鱼", DA15209314015, 4, 4000}},
        {"15209411002", {u8"白条鱼", DA15209411002, 1, 4000}},
        {"15209412002", {u8"白条鱼", DA15209412002, 2, 4000}},
        {"15209412003", {u8"横纹鱼", DA15209412003, 2, 4000}},
        {"15209413003", {u8"横纹鱼", DA15209413003, 3, 4000}},
        {"15209414010", {u8"红宝石鱼", DA15209414010, 4, 4000}},
        {"15209414012", {u8"长吻象鼻鱼", DA15209414012, 4, 4000}},
        {"15209414018", {u8"非洲蝴蝶鱼", DA15209414018, 4, 4000}},
        {"15209415010", {u8"红宝石鱼", DA15209415010, 5, 4000}},
        {"15209415012", {u8"长吻象鼻鱼", DA15209415012, 5, 4000}},
        {"15209415018", {u8"非洲蝴蝶鱼", DA15209415018, 5, 4000}},
        {"15209416021", {u8"蓝宝石雷龙鱼", DA15209416021, 6, 4000}},
        {"15209416028", {u8"阿萨拉蓝袖鲷", DA15209416028, 6, 4000}},
        {"15209422005", {u8"花鲢鱼", DA15209422005, 2, 4000}},
        {"15209423005", {u8"花鲢鱼", DA15209423005, 3, 4000}},
        {"15209500001", {u8"阿萨拉牌-黑桃A", DA15209500001, 4, 25000}},
        {"15209500002", {u8"阿萨拉牌-红桃A", DA15209500002, 4, 25000}},
        {"15209500003", {u8"阿萨拉牌-梅花A", DA15209500003, 4, 25000}},
        {"15209500004", {u8"阿萨拉牌-方片A", DA15209500004, 4, 25000}},
        {"15209500005", {u8"阿萨拉牌-黑桃2", DA15209500005, 2, 1000}},
        {"15209500006", {u8"阿萨拉牌-红桃2", DA15209500006, 2, 1000}},
        {"15209500007", {u8"阿萨拉牌-梅花2", DA15209500007, 2, 1000}},
        {"15209500008", {u8"阿萨拉牌-方片2", DA15209500008, 2, 1000}},
        {"15209500009", {u8"阿萨拉牌-黑桃3", DA15209500009, 2, 1000}},
        {"15209500010", {u8"阿萨拉牌-红桃3", DA15209500010, 2, 1000}},
        {"15209500011", {u8"阿萨拉牌-梅花3", DA15209500011, 2, 1000}},
        {"15209500012", {u8"阿萨拉牌-方片3", DA15209500012, 2, 1000}},
        {"15209500013", {u8"阿萨拉牌-黑桃4", DA15209500013, 2, 1500}},
        {"15209500014", {u8"阿萨拉牌-红桃4", DA15209500014, 2, 1500}},
        {"15209500015", {u8"阿萨拉牌-梅花4", DA15209500015, 2, 1500}},
        {"15209500016", {u8"阿萨拉牌-方片4", DA15209500016, 2, 1500}},
        {"15209500017", {u8"阿萨拉牌-黑桃5", DA15209500017, 2, 1500}},
        {"15209500018", {u8"阿萨拉牌-红桃5", DA15209500018, 2, 1500}},
        {"15209500019", {u8"阿萨拉牌-梅花5", DA15209500019, 2, 1500}},
        {"15209500020", {u8"阿萨拉牌-方片5", DA15209500020, 2, 1500}},
        {"15209500021", {u8"阿萨拉牌-黑桃6", DA15209500021, 2, 2000}},
        {"15209500022", {u8"阿萨拉牌-红桃6", DA15209500022, 2, 2000}},
        {"15209500023", {u8"阿萨拉牌-梅花6", DA15209500023, 2, 2000}},
        {"15209500024", {u8"阿萨拉牌-方片6", DA15209500024, 2, 2000}},
        {"15209500025", {u8"阿萨拉牌-黑桃7", DA15209500025, 2, 2500}},
        {"15209500026", {u8"阿萨拉牌-红桃7", DA15209500026, 2, 2500}},
        {"15209500027", {u8"阿萨拉牌-梅花7", DA15209500027, 2, 2500}},
        {"15209500028", {u8"阿萨拉牌-方片7", DA15209500028, 2, 2500}},
        {"15209500029", {u8"阿萨拉牌-黑桃8", DA15209500029, 2, 3000}},
        {"15209500030", {u8"阿萨拉牌-红桃8", DA15209500030, 2, 3000}},
        {"15209500031", {u8"阿萨拉牌-梅花8", DA15209500031, 2, 3000}},
        {"15209500032", {u8"阿萨拉牌-方片8", DA15209500032, 2, 3000}},
        {"15209500033", {u8"阿萨拉牌-黑桃9", DA15209500033, 2, 3500}},
        {"15209500034", {u8"阿萨拉牌-红桃9", DA15209500034, 2, 3500}},
        {"15209500035", {u8"阿萨拉牌-梅花9", DA15209500035, 2, 3500}},
        {"15209500036", {u8"阿萨拉牌-方片9", DA15209500036, 2, 3500}},
        {"15209500037", {u8"阿萨拉牌-黑桃10", DA15209500037, 2, 4000}},
        {"15209500038", {u8"阿萨拉牌-红桃10", DA15209500038, 2, 4000}},
        {"15209500039", {u8"阿萨拉牌-梅花10", DA15209500039, 2, 4000}},
        {"15209500040", {u8"阿萨拉牌-方片10", DA15209500040, 2, 4000}},
        {"15209500041", {u8"阿萨拉牌-黑桃J", DA15209500041, 3, 10000}},
        {"15209500042", {u8"阿萨拉牌-红桃J", DA15209500042, 3, 10000}},
        {"15209500043", {u8"阿萨拉牌-梅花J", DA15209500043, 3, 10000}},
        {"15209500044", {u8"阿萨拉牌-方片J", DA15209500044, 3, 10000}},
        {"15209500045", {u8"阿萨拉牌-黑桃Q", DA15209500045, 3, 11000}},
        {"15209500046", {u8"阿萨拉牌-红桃Q", DA15209500046, 3, 11000}},
        {"15209500047", {u8"阿萨拉牌-梅花Q", DA15209500047, 3, 11000}},
        {"15209500048", {u8"阿萨拉牌-方片Q", DA15209500048, 3, 11000}},
        {"15209500049", {u8"阿萨拉牌-黑桃K", DA15209500049, 3, 12000}},
        {"15209500050", {u8"阿萨拉牌-红桃K", DA15209500050, 3, 12000}},
        {"15209500051", {u8"阿萨拉牌-梅花K", DA15209500051, 3, 12000}},
        {"15209500052", {u8"阿萨拉牌-方片K", DA15209500052, 3, 12000}},
        {"15209500053", {u8"阿萨拉牌-小王", DA15209500053, 5, 100000}},
        {"15209500054", {u8"阿萨拉牌-大王", DA15209500054, 6, 888888}},
        {"15209500055", {u8"阿萨拉牌-牌盒", DA15209500055, 6, 188000}},
        {"15209600001", {u8"契约之钥", DA15209600001, 6, 20000}},
        {"15209600002", {u8"赤诚之钥", DA15209600002, 5, 12000}},
        {"15209600003", {u8"勇毅之钥", DA15209600003, 5, 12000}},
        {"15209600004", {u8"牺牲之钥", DA15209600004, 5, 12000}},
        {"15209600005", {u8"希望之钥", DA15209600005, 4, 8000}},
        {"15209600006", {u8"仁悯之钥", DA15209600006, 4, 8000}},
        {"15209600007", {u8"智慧之钥", DA15209600007, 4, 8000}},
        {"15209600020", {u8"待破译的大红砖", DA15209600020, 5, 366666}},
        {"15209600021", {u8"待破译的大红砖", DA15209600021, 5, 166666}},
        {"15209600022", {u8"头盔兑换券", DA15209600022, 4, 100000}},
        {"15209600023", {u8"护甲兑换券", DA15209600023, 4, 100000}},
        {"15209700001", {u8"讯息纸条", DA15209700001, 6, 1000}},
        {"15209700002", {u8"讯息纸条", DA15209700002, 5, 1000}},
        {"15209700003", {u8"讯息纸条", DA15209700003, 4, 1000}},
        {"15209700004", {u8"讯息纸条", DA15209700004, 3, 1000}},
        {"15209700005", {u8"讯息纸条", DA15209700005, 2, 1000}},
        {"15209700006", {u8"讯息纸条", DA15209700006, 1, 1000}},
        {"15209800001", {u8"天降红包", DA15209800001, 3, 5000}},
        {"15209800002", {u8"天降红包", DA15209800002, 4, 50000}},
        {"15209800003", {u8"天降红包", DA15209800003, 5, 88888}},
        {"15209800004", {u8"天降红包", DA15209800004, 6, 188888}},
        {"15209800005", {u8"天降红包", DA15209800005, 6, 888888}},
        {"15209800006", {u8"心意红包", DA15209800006, 1, 1}},
        {"15209800007", {u8"心意红包", DA15209800007, 2, 3001}},
        {"15209800008", {u8"心意红包", DA15209800008, 3, 5001}},
        {"15209800009", {u8"心意红包", DA15209800009, 4, 10001}},
        {"15209800010", {u8"心意红包", DA15209800010, 5, 50001}},
        {"15209800011", {u8"心意红包", DA15209800011, 6, 150001}},
        {"15209800012", {u8"心意红包", DA15209800012, 6, 500001}},
        {"15209800101", {u8"开金喜礼", DA15209800101, 6, 1}},
        {"15209800102", {u8"开金喜礼", DA15209800102, 6, 1}},
        {"15209800103", {u8"开金喜礼", DA15209800103, 6, 1}},
        {"15209800104", {u8"开金喜礼", DA15209800104, 6, 1}},
        {"15209800105", {u8"开金喜礼", DA15209800105, 6, 1}},
        {"15209800106", {u8"接红运礼", DA15209800106, 6, 1}},
        {"15209800107", {u8"接红运礼", DA15209800107, 6, 1}},
        {"15209800108", {u8"接红运礼", DA15209800108, 6, 1}},
        {"15209800109", {u8"接红运礼", DA15209800109, 6, 1}},
        {"15209800110", {u8"接红运礼", DA15209800110, 6, 1}},
        {"15209800111", {u8"开金喜礼", DA15209800111, 6, 1}},
        {"15209800112", {u8"开金喜礼", DA15209800112, 6, 1}},
        {"15209800113", {u8"开金喜礼", DA15209800113, 6, 1}},
        {"15209800114", {u8"开金喜礼", DA15209800114, 6, 1}},
        {"15209800115", {u8"开金喜礼", DA15209800115, 6, 1}},
        {"15209800116", {u8"接红运礼", DA15209800116, 6, 1}},
        {"15209800117", {u8"接红运礼", DA15209800117, 6, 1}},
        {"15209800118", {u8"接红运礼", DA15209800118, 6, 1}},
        {"15209800119", {u8"接红运礼", DA15209800119, 6, 1}},
        {"15209800120", {u8"接红运礼", DA15209800120, 6, 1}},
        {"15209800121", {u8"唐吉赠礼", DA15209800121, 6, 1}},
        {"15209900001", {u8"拼手气红包", DA15209900001, 4, 1}},
        {"15209900002", {u8"拼手气红包", DA15209900002, 5, 1}},
        {"15209900003", {u8"拼手气红包", DA15209900003, 6, 1}},
        {"15209900004", {u8"拼手气红包", DA15209900004, 5, 1}},
        {"15209900005", {u8"拼手气红包", DA15209900005, 6, 1}},
        {"15209900006", {u8"拼手气红包", DA15209900006, 6, 1}},
        {"15209900007", {u8"拼手气红包", DA15209900007, 4, 1}},
        {"15209900008", {u8"拼手气红包", DA15209900008, 4, 1}},
        {"15209900009", {u8"拼手气红包", DA15209900009, 5, 1}},
        {"15209900010", {u8"拼手气红包", DA15209900010, 6, 1}},
        {"15209900021", {u8"开金喜礼", DA15209900021, 6, 1}},
        {"15209900022", {u8"接红运礼", DA15209900022, 6, 1}},
        {"15209900023", {u8"开金喜礼", DA15209900023, 6, 1}},
        {"15209900024", {u8"接红运礼", DA15209900024, 6, 1}},
        {"15300900010", {u8"新制口琴", NULL, 6, 288888}},
        {"15300900011", {u8"守夜人口琴", DA15300900011, 6, 288888}},

        // 物资箱与砖
        {"16110000001", {u8"大坝机关盒", DA16110000001, 3, 0}},
        {"16110000002", {u8"曼德尔砖零号机", DA16110000002, 6, 0}},
        {"16110000003", {u8"曼德尔砖初号机", DA16110000003, 6, 0}},
        {"16110000004", {u8"曼德尔砖二号机", DA16110000004, 5, 0}},
        {"16110000005", {u8"迷你曼德尔砖-碳纤维", DA16110000005, 3, 0}},
        {"16110000006", {u8"标准曼德尔砖-阿萨拉风情", DA16110000006, 4, 0}},
        {"16110000013", {u8"曼德尔砖-突围行动", DA16110000013, 5, 0}},
        {"16110000014", {u8"曼德尔砖-棱镜攻势", DA16110000014, 5, 0}},
        {"16110000015", {u8"曼德尔砖-突围行动", DA16110000015, 5, 0}},
        {"16110000017", {u8"曼德尔砖-美杜莎", DA16110000014, 5, 0}},
        {"16110000018", {u8"曼德尔砖-电玩高手", DA16110000014, 5, 0}},
        {"16110000019", {u8"曼德尔砖-命运王牌", DA16110000019, 5, 0}},
        {"16110000020", {u8"曼德尔砖-气象感应", DA16110000020, 5, 0}},
        {"16110000021", {u8"曼德尔砖-棱镜攻势S2", DA16110000021, 5, 0}},
        {"16110000022", {u8"曼德尔砖-悬赏令", DA16110000022, 5, 0}},
        {"16110000023", {u8"曼德尔砖-电玩高手S2", DA16110000023, 5, 0}},
        {"16110000024", {u8"曼德尔砖-造物纪元", DA16110000024, 5, 0}},
        {"16110000025", {u8"曼德尔砖-群星", DA16110000025, 5, 0}},
        {"16110000026", {u8"曼德尔砖-疾光魅影", DA16110000026, 5, 0}},
        {"16110000027", {u8"曼德尔砖-王者之剑", DA16110000027, 5, 0}},
        {"16110001001", {u8"图灵砖-骇爪的玩具盒", DA16110001001, 5, 100000}},
        {"16110001002", {u8"图灵砖-粥粥乐队", DA16110001002, 5, 100000}},
        {"16110001003", {u8"图灵砖-阿萨拉幻想", DA16110001003, 5, 100000}},
        {"16110001005", {u8"图灵砖-丛林派对", DA16110001005, 5, 100000}},
        {"16110001006", {u8"图灵砖-祥瑞送福", DA16110001006, 5, 100000}},
        {"16110001007", {u8"图灵砖-塔罗牌", DA16110001007, 5, 100000}},
        {"16110001008", {u8"图灵砖-时之律", DA16110001008, 5, 100000}},
        {"16110001009", {u8"图灵砖-洲年贺礼", DA16110001009, 5, 100000}},
        {"16110001010", {u8"图灵砖-神域忆章", DA16110001010, 5, 100000}},
        {"16110003001", {u8"曼德尔单元", DA16110003001, 5, 10000}},
        {"16110900002", {u8"雷斯认证箱", DA16110900002, 5, 5000}},
        {"16110900003", {u8"隐秘协议箱#L4", NULL, 5, 5000}},
        {"16110900004", {u8"隐秘协议箱#L1", NULL, 5, 5000}},
        {"16110900005", {u8"隐秘协议箱#L2", NULL, 5, 5000}},
        {"16110900006", {u8"隐秘协议箱#L3", NULL, 5, 5000}},
        {"16110900007", {u8"赛伊德认证箱", DA16110900007, 5, 5000}},
        {"16110900008", {u8"隐秘协议箱#D4", NULL, 5, 5000}},
        {"16110900009", {u8"隐秘协议箱#D1", NULL, 5, 5000}},
        {"16110900010", {u8"隐秘协议箱#D2", NULL, 5, 5000}},
        {"16110900011", {u8"隐秘协议箱#D3", NULL, 5, 5000}},
        {"16110900012", {u8"隐秘协议箱#D5", NULL, 5, 5000}},
        {"16110900013", {u8"隐秘协议箱#L5", NULL, 5, 5000}},
        {"16110900014", {u8"隐秘协议箱#S1", NULL, 5, 5000}},
        {"16110900015", {u8"隐秘协议箱#S2", NULL, 5, 5000}},
        {"16110900016", {u8"隐秘协议箱#S3", NULL, 5, 5000}},
        {"16110900017", {u8"隐秘协议箱#L6", NULL, 5, 5000}},
        {"16110900018", {u8"德穆兰认证箱", DA16110900018, 5, 5000}},
        {"16110900019", {u8"隐秘协议箱#B1", NULL, 5, 5000}},
        {"16110900020", {u8"隐秘协议箱#B2", NULL, 5, 5000}},
        {"16110900021", {u8"隐秘协议箱#B3", NULL, 5, 5000}},
        {"16110900022", {u8"【蓝鹰】HAAVK-64认证箱", DA16110900022, 5, 5000}},
        {"16110900023", {u8"隐秘协议箱#D6", NULL, 5, 5000}},
        {"16110900024", {u8"诺翁计划物资箱", DA16110900024, 4, 5000}},
        {"16110900025", {u8"G.T.I.冬日盲盒", DA16110900025, 5, 10000}},
        {"16110900026", {u8"隐秘协议箱#B4", NULL, 5, 5000}},
        {"16110900027", {u8"隐秘协议箱#X1", NULL, 5, 5000}},
        {"16110900028", {u8"隐秘协议箱#X2", NULL, 5, 5000}},
        {"16110900029", {u8"隐秘协议箱#X3", NULL, 5, 5000}},
        {"16110900030", {u8"隐秘协议箱#X4", NULL, 5, 5000}},
        {"16110900031", {u8"隐秘协议箱#B5", NULL, 5, 5000}},
        {"16110900032", {u8"新春红包", DA16110900032, 5, 8888}},
        {"16110900033", {u8"隐秘协议箱#L7", NULL, 5, 5000}},
        {"16110900034", {u8"隐秘协议箱#D7", NULL, 5, 5000}},
        {"16110900035", {u8"隐秘协议箱#S4", NULL, 5, 5000}},
        {"16110900036", {u8"隐秘协议箱#B6", NULL, 5, 5000}},
        {"16110900037", {u8"隐秘协议箱#D8", NULL, 5, 5000}},
        {"16110900038", {u8"隐秘协议箱#T1", NULL, 5, 5000}},
        {"16110900039", {u8"隐秘协议箱#T2", NULL, 5, 5000}},
        {"16110900040", {u8"隐秘协议箱#T3", NULL, 5, 5000}},
        {"16110900041", {u8"隐秘协议箱#T4", NULL, 5, 5000}},
        {"16110900042", {u8"大坝普通藏宝箱", DA16110900042, 6, 8888}},
        {"16110900043", {u8"大坝贵族优品宝藏", DA16110900043, 6, 18888}},
        {"16110900044", {u8"大坝贵族极品宝藏", DA16110900044, 6, 18888}},
        {"16110900045", {u8"大坝王室优品宝藏", DA16110900045, 6, 18888}},
        {"16110900046", {u8"大坝王室极品宝藏", DA16110900046, 6, 18888}},
        {"16110900047", {u8"巴克什普通宝藏", DA16110900047, 6, 8888}},
        {"16110900048", {u8"巴克什贵族优品宝藏", DA16110900048, 6, 18888}},
        {"16110900049", {u8"巴克什贵族极品宝藏", DA16110900049, 6, 18888}},
        {"16110900050", {u8"巴克什王室优品宝藏", DA16110900050, 6, 18888}},
        {"16110900051", {u8"隐秘协议箱#D9", NULL, 5, 5000}},
        {"16110900052", {u8"隐秘协议箱#D10", NULL, 5, 5000}},
        {"16110900053", {u8"隐秘协议箱#D11", NULL, 5, 5000}},
        {"16110900054", {u8"隐秘协议箱#D12", NULL, 5, 5000}},
        {"16110900055", {u8"隐秘协议箱#D13", NULL, 5, 5000}},
        {"16110900056", {u8"巴克什王室极品宝藏", DA16110900056, 6, 18888}},
        {"16110900057", {u8"长弓溪谷普通宝藏", DA16110900057, 6, 8888}},
        {"16110900058", {u8"长弓溪谷贵族优品宝藏", DA16110900058, 6, 18888}},
        {"16110900059", {u8"长弓溪谷贵族极品宝藏", DA16110900059, 6, 18888}},
        {"16110900060", {u8"长弓溪谷王室优品宝藏", DA16110900060, 6, 18888}},
        {"16110900061", {u8"长弓溪谷王室极品宝藏", DA16110900061, 6, 18888}},
        {"16110900062", {u8"隐秘协议箱#D14", DA16110900062, 5, 5000}},
        {"16110900063", {u8"隐秘协议箱#D15", DA16110900063, 5, 5000}},
        {"16110900064", {u8"隐秘协议箱#D16", DA16110900064, 5, 5000}},
        {"16110900065", {u8"渡鸦之眼Ⅰ", DA16110900065, 6, 80000}},
        {"16110900066", {u8"渡鸦之眼Ⅱ", DA16110900066, 6, 150000}},
        {"16110900067", {u8"渡鸦之眼Ⅲ", DA16110900067, 6, 250000}},
        {"16110900068", {u8"红运福袋", DA16110900068, 4, 38888}},
        {"16110900069", {u8"暴风少年物资箱", DA16110900069, 6, 250000}},
        {"16110900070", {u8"六套福袋", DA16110900070, 6, 66666}},
        {"16110900071", {u8"海底捞蚌", DA16110900071, 6, 66666}},
        {"16110900072", {u8"拼手气红包物资箱", DA16110900072, 6, 100000}},
        {"16110900073", {u8"大红砖Ⅰ", DA16110900073, 6, 50000}},
        {"16110900074", {u8"大红砖Ⅱ", DA16110900074, 6, 100000}},
        {"16110900075", {u8"大红砖Ⅲ", DA16110900075, 6, 170000}},
        {"16110900076", {u8"隐秘协议箱#A1", DA16110900076, 5, 5000}},
        {"16110900077", {u8"隐秘协议箱#A2", DA16110900077, 5, 5000}},
        {"16110900078", {u8"隐秘协议箱#A3", DA16110900078, 5, 5000}},
        {"16110900079", {u8"隐秘协议箱#A4", DA16110900079, 5, 5000}},
        {"16110900080", {u8"隐秘协议箱#A5", DA16110900080, 5, 5000}},
        {"16110900081", {u8"隐秘协议箱#A6", DA16110900081, 5, 5000}},
        {"16110900082", {u8"隐秘协议箱#A7", DA16110900082, 5, 5000}},
        {"16110900083", {u8"隐秘协议箱#A8", DA16110900083, 5, 5000}},
        {"16110900084", {u8"隐秘协议箱#A9", DA16110900084, 5, 5000}},
        {"16110900085", {u8"H1000箱子", DA16110900085, 5, 5000}},
        {"16110900086", {u8"大红砖Ⅰ", DA16110900086, 6, 50000}},
        {"16110900087", {u8"大红砖Ⅱ", DA16110900087, 6, 100000}},
        {"16110900088", {u8"大红砖Ⅲ", DA16110900088, 6, 170000}},
        {"16111000004", {u8"无法破译的曼德尔砖", DA16111000004, 4, 20000}},
        {"16111000005", {u8"无法破译的曼德尔砖", DA16111000005, 2, 20000}},
        {"16111000006", {u8"无法破译的曼德尔砖", DA16111000006, 3, 20000}},
        {"16111000007", {u8"无法破译的曼德尔砖", DA16111000007, 4, 20000}},
        {"16111000013", {u8"无法破译的曼德尔砖", DA16111000013, 4, 20000}},
        {"16111000014", {u8"无法破译的曼德尔砖", DA16111000014, 4, 20000}},
        {"16111000015", {u8"无法破译的曼德尔砖", NULL, 4, 20000}},
        {"16111000017", {u8"无法破译的曼德尔砖", DA16111000017, 4, 20000}},
        {"16111000018", {u8"无法破译的曼德尔砖", DA16111000018, 4, 20000}},
        {"16111000019", {u8"无法破译的曼德尔砖", DA16111000019, 4, 20000}},
        {"16111000020", {u8"无法破译的曼德尔砖", DA16111000020, 4, 20000}},
        {"16111000021", {u8"无法破译的曼德尔砖", DA16111000021, 4, 20000}},
        {"16111000022", {u8"无法破译的曼德尔砖", DA16111000022, 4, 20000}},
        {"16111000023", {u8"无法破译的曼德尔砖", DA16111000023, 4, 20000}},
        {"16111000024", {u8"无法破译的曼德尔砖", DA16111000024, 4, 20000}},
        {"16111000025", {u8"无法破译的曼德尔砖", DA16111000025, 4, 20000}},
        {"16111000026", {u8"无法破译的曼德尔砖", DA16111000026, 4, 20000}},
        {"16111000027", {u8"无法破译的曼德尔砖", DA16111000027, 4, 20000}},
        {"16112000004", {u8"待破译的曼德尔砖", DA16112000004, 5, 0}},
        {"16112000005", {u8"待破译的曼德尔砖", DA16112000005, 3, 0}},
        {"16112000006", {u8"待破译的曼德尔砖", DA16112000006, 4, 0}},
        {"16112000007", {u8"待破译的曼德尔砖", DA16112000007, 5, 0}},
        {"16112000013", {u8"待破译的曼德尔砖", DA16112000013, 5, 0}},
        {"16112000014", {u8"待破译的曼德尔砖", DA16112000014, 5, 0}},
        {"16112000015", {u8"待破译的曼德尔砖", DA16112000015, 5, 0}},
        {"16112000017", {u8"待破译的曼德尔砖", DA16112000017, 5, 0}},
        {"16112000018", {u8"待破译的曼德尔砖", DA16112000018, 5, 0}},
        {"16112000019", {u8"待破译的曼德尔砖", DA16112000019, 5, 0}},
        {"16112000020", {u8"待破译的曼德尔砖", DA16112000020, 5, 0}},
        {"16112000021", {u8"待破译的曼德尔砖", DA16112000021, 5, 0}},
        {"16112000022", {u8"待破译的曼德尔砖", DA16112000022, 5, 0}},
        {"16112000023", {u8"待破译的曼德尔砖", DA16112000023, 5, 0}},
        {"16112000024", {u8"待破译的曼德尔砖", DA16112000024, 5, 0}},
        {"16112000025", {u8"待破译的曼德尔砖", DA16112000025, 5, 0}},
        {"16112000026", {u8"待破译的曼德尔砖", DA16112000026, 5, 0}},
        {"16112000027", {u8"待破译的曼德尔砖", DA16112000027, 5, 0}},
        {"16112003001", {u8"烽火挑战砖", DA16112003001, 5, 0}},
        {"16113003001", {u8"曼德尔单元", DA16113003001, 5, 10000}},

        // 武器
        {"18010000001", {u8"M4A1突击步枪", DA18010000001, 0, 61863}},
        {"18010000006", {u8"AKM突击步枪", DA18010000006, 0, 60077}},
        {"18010000008", {u8"QBZ95-1突击步枪", DA18010000008, 0, 31068}},
        {"18010000010", {u8"AKS-74U突击步枪", DA18010000010, 0, 10048}},
        {"18010000011", {u8"QBZ-17突击步枪", DA18010000011, 0, 2}},
        {"18010000012", {u8"ASh-12战斗步枪", DA18010000012, 0, 106631}},
        {"18010000013", {u8"K416突击步枪", DA18010000013, 0, 106104}},
        {"18010000014", {u8"M16A4突击步枪", DA18010000014, 0, 10235}},
        {"18010000015", {u8"AUG突击步枪", DA18010000015, 0, 61114}},
        {"18010000016", {u8"M7战斗步枪", DA18010000016, 0, 106804}},
        {"18010000017", {u8"SG552突击步枪", DA18010000017, 0, 31234}},
        {"18010000018", {u8"AK-12突击步枪", DA18010000018, 0, 60252}},
        {"18010000020", {u8"橙色AK", DA18010000020, 0, 2}},
        {"18010000021", {u8"SCAR-H战斗步枪", DA18010000021, 0, 60190}},
        {"18010000022", {u8"CZ805", DA18010000022, 0, 2}},
        {"18010000023", {u8"G3战斗步枪", DA18010000023, 0, 31232}},
        {"18010000024", {u8"PTR-32突击步枪", DA18010000024, 0, 30578}},
        {"18010000025", {u8"K33突击步枪", DA18010000025, 0, 0}},
        {"18010000031", {u8"CAR-15突击步枪", DA18010000031, 0, 10253}},
        {"18010000037", {u8"AS Val突击步枪", DA18010000037, 0, 104751}},
        {"18010000038", {u8"腾龙突击步枪", DA18010000038, 1, 60077}},
        {"18010000039", {u8"AKS74U 机匣", NULL, 1, 0}},
        {"18010000040", {u8"K437突击步枪", DA18010000040, 0, 106804}},
        {"18010000041", {u8"ASh-12战斗步枪", DA18010000041, 0, 0}},
        {"18010000042", {u8"KC17突击步枪", DA18010000042, 0, 104751}},
        {"18010000043", {u8"MK47突击步枪", DA18010000043, 0, 106631}},
        {"18010000044", {u8"MCX LT突击步枪", DA18010000044, 0, 61114}},
        {"18010000045", {u8"AR57突击步枪", DA18010000045, 0, 106631}},
        {"18010000046", {u8"M4A1突击步枪", DA18010000046, 0, 61863}},
        {"18010000047", {u8"CAR-15突击步枪", DA18010000047, 0, 10253}},
        {"18010000048", {u8"SCAR-H战斗步枪", DA18010000048, 0, 60190}},
        {"18010000049", {u8"RM277突击步枪", DA18010000049, 0, 60490}},
        {"18010000051", {u8"MDR突击步枪", DA18010000051, 0, 104063}},
        {"18010000052", {u8"AN94突击步枪", DA18010000052, 0, 60252}},
        {"18010000053", {u8"VSH-M 突击步枪", NULL, 0, 0}},
        {"18020000001", {u8"MP5冲锋枪", DA18020000001, 0, 30732}},
        {"18020000002", {u8"P90冲锋枪", DA18020000002, 0, 60955}},
        {"18020000003", {u8"Vector冲锋枪", DA18020000003, 0, 104290}},
        {"18020000004", {u8"UZI冲锋枪", DA18020000004, 0, 10046}},
        {"18020000005", {u8"野牛冲锋枪", DA18020000005, 0, 10084}},
        {"18020000006", {u8"SMG-45冲锋枪", DA18020000006, 0, 30456}},
        {"18020000008", {u8"SR-3M紧凑突击步枪", DA18020000008, 0, 60543}},
        {"18020000009", {u8"勇士冲锋枪", DA18020000009, 0, 30410}},
        {"18020000010", {u8"MP7冲锋枪", DA18020000010, 0, 104290}},
        {"18020000011", {u8"QCQ171冲锋枪", DA18020000011, 0, 60543}},
        {"18020000012", {u8"MK4冲锋枪", DA18020000012, 0, 104063}},
        {"18020000046", {u8"汤姆逊冲锋枪", DA18020000046, 0, 30375}},
        {"18030000001", {u8"M1014霰弹枪", DA18030000001, 0, 21263}},
        {"18030000002", {u8"S12K霰弹枪", DA18030000002, 0, 25515}},
        {"18030000003", {u8"S12K霰弹枪", NULL, 0, 2}},
        {"18030000004", {u8"M870霰弹枪", DA18030000004, 0, 4000}},
        {"18030000005", {u8"725双管霰弹枪", DA18030000005, 0, 25515}},
        {"18030000006", {u8"FS-12霰弹枪", DA18030000006, 0, 37800}},
        {"18040000001", {u8"PKM通用机枪", DA18040000001, 0, 60793}},
        {"18040000002", {u8"M249轻机枪", DA18040000002, 0, 60918}},
        {"18040000003", {u8"M250通用机枪", DA18040000003, 0, 106804}},
        {"18040000004", {u8"QJB201轻机枪", DA18040000004, 0, 60793}},
        {"18040000007", {u8"M135转轮机枪", DA18040000007, 0, 2}},
        {"18040000008", {u8"M135转轮机枪", NULL, 0, 2}},
        {"18040000020", {u8"M3通用机枪", DA18040000020, 0, 0}},
        {"18050000002", {u8"Mini-14射手步枪", DA18050000002, 0, 27338}},
        {"18050000003", {u8"VSS射手步枪", DA18050000003, 0, 33413}},
        {"18050000004", {u8"SVD狙击步枪", DA18050000004, 0, 54000}},
        {"18050000005", {u8"M14射手步枪", DA18050000005, 0, 105475}},
        {"18050000006", {u8"SKS射手步枪", DA18050000006, 0, 19800}},
        {"18050000007", {u8"SR-25射手步枪", DA18050000007, 0, 104063}},
        {"18050000008", {u8"SR9射手步枪", DA18050000008, 0, 9000}},
        {"18050000031", {u8"PSG-1射手步枪", DA18050000031, 1, 54000}},
        {"18050000032", {u8"杠杆式步枪", DA18050000032, 0, 30375}},
        {"18050000033", {u8"SVCH精确射手步枪", DA18050000033, 0, 104063}},
        {"18060000001", {u8"CS/LR5狙击枪", DA18060000001, 0, 2}},
        {"18060000007", {u8"SV-98狙击步枪", DA18060000007, 0, 60000}},
        {"18060000008", {u8"R93狙击步枪", DA18060000008, 0, 60000}},
        {"18060000009", {u8"M700狙击步枪", DA18060000009, 0, 60000}},
        {"18060000011", {u8"AWM狙击步枪", DA18060000011, 0, 148359}},
        {"18060000030", {u8"电磁爆炸狙击枪", DA18060000030, 0, 2}},
        {"18060000031", {u8"CSLR5（BOSS武器）", DA18060000031, 0, 2}},
        {"18060000032", {u8"M700狙击步枪", NULL, 0, 66000}},
        {"18060000033", {u8"M82狙击步枪", DA18060000033, 0, 148359}},
        {"18060000034", {u8"气雾针剂枪", NULL, 0, 0}},
        {"18070000002", {u8"QSZ92G", DA18070000002, 0, 4000}},
        {"18070000003", {u8".357左轮", DA18070000003, 0, 9720}},
        {"18070000004", {u8"沙漠之鹰", DA18070000004, 0, 12150}},
        {"18070000005", {u8"G18", DA18070000005, 0, 13365}},
        {"18070000006", {u8"93R", DA18070000006, 0, 10935}},
        {"18070000007", {u8"QSZ92G", NULL, 0, 2}},
        {"18070000008", {u8"1911", NULL, 0, 2}},
        {"18070000009", {u8"FN57", NULL, 0, 2}},
        {"18070000010", {u8"G17", DA18070000010, 0, 4000}},
        {"18070000030", {u8"激素枪", NULL, 0, 2}},
        {"18070000031", {u8"弹药包", NULL, 0, 2}},
        {"18070000032", {u8"医疗包", NULL, 0, 2}},
        {"18070000033", {u8"M1911", DA18070000033, 1, 12150}},
        {"18070000034", {u8".357左轮", NULL, 0, 0}},
        {"18070000035", {u8"烟花发射器", NULL, 0, 0}},
        {"18070000036", {u8"沙漠之鹰", DA18070000036, 0, 12150}},
        {"18070000037", {u8"沙漠之鹰", DA18070000037, 0, 12150}},
        {"18080000001", {u8"RPG-7", NULL, 1, 0}},
        {"18080000002", {u8"PVE-RPG-7", NULL, 0, 2}},
        {"18080000003", {u8"AT-4发射器", NULL, 0, 2}},
        {"18080000004", {u8"烟雾发射器", NULL, 1, 0}},
        {"18080000005", {u8"毒刺发射器", NULL, 0, 2}},
        {"18080000008", {u8"镭射指示器", DA18080000008, 0, 2}},
        {"18080000009", {u8"巡飞弹发射器", NULL, 0, 2}},
        {"18080000010", {u8"突击兵手炮", NULL, 0, 2}},
        {"18080000011", {u8"虎蹲炮", NULL, 0, 2}},
        {"18080000012", {u8"反人员榴弹", NULL, 0, 2}},
        {"18080000013", {u8"EMP榴弹", NULL, 0, 2}},
        {"18080000014", {u8"标枪发射器", NULL, 0, 2}},
        {"18080000016", {u8"AT-4发射器", NULL, 0, 2}},
        {"18080000017", {u8"多功能钩爪枪", NULL, 0, 2}},
        {"18080000018", {u8"喷火器", NULL, 0, 2}},
        {"18080000019", {u8"高爆榴弹发射器", NULL, 0, 2}},
        {"18080000020", {u8"烟雾榴弹发射器", NULL, 0, 2}},
        {"18080000021", {u8"线控导弹发射器", NULL, 0, 0}},
        {"18080000026", {u8"阿萨拉线控火箭", NULL, 0, 0}},
        {"18080000029", {u8"闪光榴弹发射器", NULL, 0, 2}},
        {"18080000030", {u8"阿萨拉喷火器", NULL, 0, 2}},
        {"18100000001", {u8"喷枪", NULL, 2, 4401}},
        {"18100000002", {u8"战术匕首", NULL, 0, 0}},
        {"18100000003", {u8"多功能维修工具", NULL, 1, 1}},
        {"18100000004", {u8"除颤仪", NULL, 1, 1}},
        {"18100000006", {u8"维修锤", NULL, 1, 1}},
        {"18100000008", {u8"赤枭", NULL, 0, 0}},
        {"18100000009", {u8"黑鹰", NULL, 0, 0}},
        {"18100000010", {u8"怜悯", NULL, 0, 0}},
        {"18100000012", {u8"影锋", NULL, 0, 0}},
        {"18100000013", {u8"战术匕首", NULL, 1, 0}},
        {"18100000014", {u8"黑海", NULL, 0, 0}},
        {"18100000015", {u8"北极星", NULL, 0, 0}},
        {"18100000018", {u8"拳头", DA18100000018, 0, 0}},
        {"18100000019", {u8"龙牙", NULL, 0, 0}},
        {"18100000020", {u8"信条", NULL, 0, 0}},
        {"18100000021", {u8"处刑者", NULL, 0, 0}},
        {"18100000022", {u8"处刑者", NULL, 0, 0}},
        {"18100000023", {u8"处刑者", NULL, 0, 0}},
        {"18100000024", {u8"处刑者", NULL, 0, 0}},
        {"18100000025", {u8"暗星", NULL, 0, 0}},
        {"18100000026", {u8"坠星者", NULL, 0, 0}},
        {"18100000027", {u8"挽歌", NULL, 0, 0}},
        {"18100000029", {u8"重塑", NULL, 0, 0}},
        {"18100000030", {u8"黑伤", NULL, 0, 0}},
        {"18120000001", {u8"7.62mm轻机枪", NULL, 1, 0}},
        {"18120000002", {u8"火箭弹", NULL, 1, 0}},
        {"18120000003", {u8"40mm机炮", NULL, 1, 0}},
        {"18120000004", {u8"25mm机炮", NULL, 1, 0}},
        {"18120000005", {u8"30mm机炮", NULL, 1, 0}},
        {"18120000006", {u8"空对地导弹", NULL, 1, 0}},
        {"18120000007", {u8"防空导弹", NULL, 1, 0}},
        {"18120000008", {u8"120mm炮", NULL, 1, 0}},
        {"18120000009", {u8"轻机枪", NULL, 1, 0}},
        {"18120000010", {u8"榴弹发射器", NULL, 1, 0}},
        {"18120000011", {u8"弹幕火箭", NULL, 1, 0}},
        {"18120000012", {u8"霰弹发射器", NULL, 1, 0}},
        {"18120000013", {u8"迫击炮", NULL, 1, 0}},
        {"18120000014", {u8"火箭武器舱", NULL, 1, 0}},
        {"18120000015", {u8"30mm机炮", NULL, 1, 0}},
        {"18120000058", {u8"105mm多用途弹", NULL, 1, 0}},
        {"18120000059", {u8"105mm炮射导弹", NULL, 1, 0}},
        {"18120000060", {u8"同轴轻机枪", NULL, 1, 0}},
        {"18120000061", {u8"同轴重机枪", NULL, 1, 0}},
        {"18120000062", {u8"复合武器站-并列机枪", NULL, 1, 0}},
        {"18120000063", {u8"复合武器站-榴弹发射器", NULL, 1, 0}},
        {"18120000082", {u8"战车机枪塔", NULL, 1, 0}},
        {"18120000083", {u8"战车榴弹发射器", NULL, 1, 0}},
        {"18120000091", {u8"30mm机炮", NULL, 1, 0}},
        {"18120000107", {u8"30mm机炮", NULL, 1, 0}},
        {"18130000001", {u8"电击箭", NULL, 0, 2}},
        {"18130000002", {u8"侦察箭", NULL, 0, 2}},
        {"18130000004", {u8"气雾针剂枪", NULL, 0, 0}},
        {"18140000001", {u8"喷枪", NULL, 0, 2}},
        {"18150000001", {u8"复合弓", DA18150000001, 0, 60000}},
        {"18300000001", {u8"玻钢路亚竿", DA18300000001, 0, 0}},
        {"18300000002", {u8"金属路亚竿", DA18300000002, 0, 0}},
        {"18300000003", {u8"高碳路亚竿", DA18300000003, 0, 0}},
        {"18300000004", {u8"入门台钓竿", DA18300000004, 0, 100000}},
        {"18300000005", {u8"宗师竹竿", DA18300000005, 0, 0}},
        {"18990000003", {u8"固定机枪", NULL, 3, 5555}},
        {"18990000004", {u8"悍马机枪", NULL, 3, 5555}},
        {"18990000005", {u8"黑鹰机枪", NULL, 3, 5555}},

        // 弹药
        {"37100100001", {u8"5.56x45mm RRLP", DA556x45mm, 1, 30}},
        {"37100200001", {u8"5.56x45mm FMJ", DA556x45mm, 2, 64}},
        {"37100300001", {u8"5.56x45mm M855", DA556x45mm, 3, 226}},
        {"37100300002", {u8"5.56x45mm M855 APC", DA37100300002, 3, 182}},
        {"37100400001", {u8"5.56x45mm M855A1", DA556x45mm, 4, 591}},
        {"37100400002", {u8"5.56x45mm M855A1 APC+", DA37100400002, 4, 475}},
        {"37100400003", {u8"5.56x45mm CINDER", DA37100400003, 4, 475}},
        {"37100500001", {u8"5.56x45mm M995", DA556x45mm, 5, 1287}},
        {"37110100001", {u8"7.62x39mm LP", DA762x39mm, 1, 38}},
        {"37110200001", {u8"7.62x39mm T45M", DA762x39mm, 2, 96}},
        {"37110300001", {u8"7.62x39mm PS", DA762x39mm, 3, 281}},
        {"37110400001", {u8"7.62x39mm BP", DA762x39mm, 4, 666}},
        {"37110400002", {u8"7.62x39mm SUB", DA37110400002, 4, 596}},
        {"37110500001", {u8"7.62x39mm AP", DA762x39mm, 5, 1446}},
        {"37110500002", {u8"7.62x39mm SUB", DA37110500002, 5, 1292}},
        {"37120100001", {u8"5.45x39mm PRS", DA545x39mm, 1, 35}},
        {"37120200001", {u8"5.45x39mm T", DA545x39mm, 2, 85}},
        {"37120300001", {u8"5.45x39mm PS", DA545x39mm, 3, 249}},
        {"37120400001", {u8"5.45x39mm BT", DA545x39mm, 4, 491}},
        {"37120400002", {u8"5.45x39mm BT +P", DA37120400002, 4, 701}},
        {"37120400003", {u8"5.45x39mm BT ST", DA37120400003, 4, 687}},
        {"37120400004", {u8"5.45x39mm SPALL", DA37120400004, 4, 687}},
        {"37120500001", {u8"5.45x39mm BS", DA545x39mm, 5, 1064}},
        {"37120500002", {u8"5.45x39mm BS +P", DA37120500002, 5, 0}},
        {"37120500003", {u8"5.45 x 39mm BS ST+", DA37120500003, 5, 1037}},
        {"37130000001", {u8"5.8x42mm DBR30", DA37130000001, 4, 0}},
        {"37130200001", {u8"5.8x42mm DBP87", DA58x42mm, 2, 79}},
        {"37130300001", {u8"5.8x42mm DVP88", DA58x42mm, 3, 253}},
        {"37130400001", {u8"5.8x42mm DBP10", DA58x42mm, 4, 623}},
        {"37130400002", {u8"5.8x42mm DBP10 +P", DA37130400002, 4, 686}},
        {"37130500001", {u8"5.8x42mm DVC12", DA58x42mm, 5, 1365}},
        {"37130500002", {u8"5.8x42mm DVC12 +P", DA37130500002, 5, 1433}},
        {"37140300001", {u8"9x39mm SP5", DA9x39mm, 3, 304}},
        {"37140300002", {u8"9x39mm PAB-7", DA37140300002, 3, 276}},
        {"37140400001", {u8"9x39mm SP6", DA9x39mm, 4, 721}},
        {"37140400002", {u8"9x39mm PAB-9", DA37140400002, 4, 651}},
        {"37140500001", {u8"9x39mm BP", DA9x39mm, 5, 1299}},
        {"37150300002", {u8"6.8x51mm PLY-I", DA37150300002, 3, 331}},
        {"37150400001", {u8"6.8x51mm FMJ", DA68x51mm, 4, 854}},
        {"37150400002", {u8"6.8x51mm PLY-II", DA37150400002, 4, 684}},
        {"37150500001", {u8"6.8x51mm Hybrid", DA68x51mm, 5, 1844}},
        {"37150500002", {u8"6.8x51mm PLY-III", DA37150500002, 5, 1476}},
        {"37150600001", {u8"6.8x51mm AP", DA68x51mm, 6, 4034}},
        {"37160300001", {u8"12.7x55mm PS12A", DA127x55mm, 3, 659}},
        {"37160400001", {u8"12.7x55mm PS12", DA127x55mm, 4, 1602}},
        {"37160400002", {u8"12.7x55mm PD12双头弹", DA127x55mm, 4, 1967}},
        {"37160500001", {u8"12.7x55mm PS12B", DA127x55mm, 5, 3523}},
        {"37170200001", {u8"7.62x51mm Ultra Nosler", DA762x51mm, 2, 99}},
        {"37170300001", {u8"7.62x51mm BPZ", DA762x51mm, 3, 308}},
        {"37170400001", {u8"7.62x51mm M80", DA762x51mm, 4, 738}},
        {"37170500001", {u8"7.62x51mm M62", DA762x51mm, 5, 1967}},
        {"37170500002", {u8"7.62x51mm LS", DA37170500002, 5, 2045}},
        {"37170600001", {u8"7.62x51mm M61", DA762x51mm, 6, 6973}},
        {"37180300001", {u8"7.62x54R T46M", DA762x54mm, 3, 322}},
        {"37180400001", {u8"7.62x54R LPS", DA762x54mm, 4, 770}},
        {"37180500001", {u8"7.62x54R BT", DA762x54mm, 5, 2374}},
        {"37180600001", {u8"7.62x54R SNB", DA762x54mm, 6, 7589}},
        {"37190000001", {u8".45 ACP RIP", DA45ACP, 3, 215}},
        {"37190000002", {u8".45 ACP CT", DA37190000002, 4, 856}},
        {"37190100001", {u8".45 ACP HS", DA45ACP, 1, 38}},
        {"37190200001", {u8".45 ACP JHP", DA45ACP, 2, 96}},
        {"37190300001", {u8".45 ACP FMJ", DA45ACP, 3, 281}},
        {"37190400001", {u8".45 ACP AP", DA45ACP, 4, 665}},
        {"37190500001", {u8".45 ACP Super", DA37190500001, 5, 1297}},
        {"37200000001", {u8"9x19mm RIP", DA9x19mm, 3, 198}},
        {"37200000002", {u8"9x19mm CT", DA37200000002, 4, 733}},
        {"37200100001", {u8"9x19mm PSO", DA9x19mm, 1, 27}},
        {"37200200001", {u8"9x19mm Pst", DA9x19mm, 2, 68}},
        {"37200300001", {u8"9x19mm AP6.3", DA9x19mm, 3, 246}},
        {"37200400001", {u8"9x19mm PBP", DA9x19mm, 4, 586}},
        {"37200500001", {u8"9x19mm 7N21", DA37200500001, 5, 1171}},
        {"37200500002", {u8"9x19mm 7N30", DA37200500002, 5, 937}},
        {"37210000001", {u8"5.7x28mm R37.F", DA57x28mm, 3, 177}},
        {"37210100001", {u8"5.7x28mm SS198LF", DA57x28mm, 1, 33}},
        {"37210200001", {u8"5.7x28mm SS197SR", DA57x28mm, 2, 82}},
        {"37210300001", {u8"5.7x28mm L191", DA57x28mm, 3, 240}},
        {"37210300002", {u8"5.7x28mm HT", DA37210300002, 3, 242}},
        {"37210400001", {u8"5.7x28mm SS193", DA57x28mm, 4, 573}},
        {"37210400002", {u8"5.7x28mm HT+", DA37210400002, 4, 576}},
        {"37210500001", {u8"5.7x28mm SS190", DA57x28mm, 5, 1257}},
        {"37220000001", {u8".357 Magnum 9号霰射\"鼠弹\"", DA357Magnum, 3, 98}},
        {"37220200001", {u8".357 Magnum HP", DA357Magnum, 2, 122}},
        {"37220300001", {u8".357 Magnum JHP", DA357Magnum, 3, 359}},
        {"37220400001", {u8".357 Magnum FMJ", DA357Magnum, 4, 860}},
        {"37230200001", {u8".50 AE HP", DA50AE, 2, 124}},
        {"37230300001", {u8".50 AE JHP", DA50AE, 3, 364}},
        {"37230400001", {u8".50 AE FMJ", DA50AE, 4, 875}},
        {"37230500001", {u8".50 AE AP", DA37230500001, 5, 1493}},
        {"37240700001", {u8".338 Lap Mag AP", DA338, 6, 35532}},
        {"37250000001", {u8"12 Gauge 8.5毫米鹿弹", DA12Gauge, 3, 98}},
        {"37250000002", {u8"12 Gauge 独头 RIP", DA12Gauge, 2, 63}},
        {"37250100001", {u8"12 Gauge 7毫米鹿弹", DA12Gauge, 1, 18}},
        {"37250200002", {u8"12 Gauge 独头 GT", DA12Gauge, 2, 52}},
        {"37250300001", {u8"12 Gauge 箭形弹", DA12Gauge, 3, 268}},
        {"37250300002", {u8"12 Gauge 独头 FTX", DA12Gauge, 3, 319}},
        {"37250400002", {u8"12 Gauge 独头 AP-20", DA12Gauge, 4, 711}},
        {"37250400003", {u8"12 Gauge 龙息弹", DA37250400003, 4, 800}},
        {"37250400004", {u8"12 Gauge 独头 APX", DA37250400004, 4, 908}},
        {"37250400005", {u8"12 Gauge DART", DA37250400005, 4, 800}},
        {"37250500002", {u8"12 Gauge 独头 APZ", DA37250500002, 5, 0}},
        {"37260000002", {u8"4.6x30mm CT", DA37260000002, 4, 733}},
        {"37260200001", {u8"4.6x30mm Action SX", DA37260200001, 2, 69}},
        {"37260300001", {u8"4.6x30mm Subsonic SX", DA46x30mm, 3, 207}},
        {"37260400001", {u8"4.6x30mm FMJ SX", DA46x30mm, 4, 495}},
        {"37260400002", {u8"4.6x30mm FMJ ST", DA37260400002, 4, 497}},
        {"37260500001", {u8"4.6x30mm AP SX", DA46x30mm, 5, 1082}},
        {"37260500002", {u8"4.6x30mm AP ST", DA37260500002, 5, 1071}},
        {"37260600001", {u8"4.6x30mm Ultra SX", DA37260600001, 6, 0}},
        {"37270300001", {u8"玻纤柳叶箭矢", DA37270300001, 3, 559}},
        {"37270400001", {u8"碳纤维刺骨箭矢", DA37270400001, 4, 1364}},
        {"37270500001", {u8"碳纤维穿甲箭矢", DA37270500001, 5, 2894}},
        {"37270500002", {u8"碳纤维散射箭矢", DA37270500002, 5, 2491}},
        {"37280300001", {u8".300 BLK V-Max", DA37280300001, 3, 287}},
        {"37280300002", {u8".300 BLK SUB", DA37280300002, 3, 249}},
        {"37280400001", {u8".300 BLK FMJ", DA37280400001, 4, 672}},
        {"37280400002", {u8".300 BLK SUB", DA37280400002, 4, 586}},
        {"37280400003", {u8".300 BLK TIV", DA37280400003, 4, 672}},
        {"37280500001", {u8".300 BLK TAC-TX", DA37280500001, 5, 1443}},
        {"37280500003", {u8".300 BLK TTV", DA37280500003, 5, 1587}},
        {"37290300001", {u8"45-70 Govt RN", DA37290300001, 3, 524}},
        {"37290400001", {u8"45-70 Govt FMJ", DA37290400001, 4, 1213}},
        {"37290500001", {u8"45-70 Govt FTX", DA37290500001, 5, 2715}},
        {"37300500001", {u8".50BMG Full Metal Jacket", NULL, 5, 287}},
        {"37300600001", {u8".50 BMG M10 RAZOR", DA37300600001, 6, 9096}},
        {"37300600002", {u8".50 BMG M3 K-0", DA37300600002, 6, 9096}},
        {"37300700001", {u8".50 BMG M903 SLAP", DA37300700001, 6, 26649}},
        {"37310100001", {u8"标准亮片", DA37310100001, 1, 0}},
        {"37310200001", {u8"高对比刺激亮片", DA37310200001, 2, 0}},
        {"37310200002", {u8"荧光震动亮片", DA37310200002, 2, 0}},
        {"37310300001", {u8"精准猎食拟饵", DA37310300001, 3, 0}},
        {"37310300002", {u8"深水探测拟饵", DA37310300002, 3, 0}},
        {"37310400001", {u8"高频摆尾软饵", DA37310400001, 4, 0}},
        {"37310400002", {u8"领地刺激拟饵", DA37310400002, 4, 0}},
        {"37310500001", {u8"深潜巨物震动饵", DA37310500001, 5, 0}},
        {"37310500002", {u8"钢珠声诱拟饵", DA37310500002, 5, 0}},
        {"37310600001", {u8"镀金竞技级拟饵", DA37310600001, 6, 0}},
        {"37320100001", {u8"基础谷物团饵", DA37320100001, 1, 0}},
        {"37320300001", {u8"强化诱食团饵", DA37320300001, 3, 0}},
        {"37320400001", {u8"精制竞技团饵", DA37320400001, 4, 0}},
        {"37320500001", {u8"精制竞技团饵", DA37320500001, 5, 0}},
        {"37320600001", {u8"红虫秘制饵", DA37320600001, 6, 0}},

    };
}
