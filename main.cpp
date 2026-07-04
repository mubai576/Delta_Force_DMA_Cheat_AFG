#include <iostream>
#include "main.h"
#include "ImguiBase/imguibase.h"
#include "Memory/Mem.h"
#include "Function/Function.h"
#include "Read/Read.h"
#include "RTModel/RTModel.h"
#include "AimBot/AimBot.h"

static const char* Process = "DeltaForceClient-Win64-Shipping.exe";
std::filesystem::path currentDir;

int main()
{
    char customdrive_path[10];  // 调整大小，允许存储完整的用户输入
    printf("请选择是否需要处理动态CR3:\n 1.需要\n 2.不需要\n");

    fgets(customdrive_path, sizeof(customdrive_path), stdin);  // 获取用户输入
    customdrive_path[strcspn(customdrive_path, "\n")] = 0;  // 去除换行符

    // 使用 strcmp 函数进行字符串内容比较
    if (strcmp(customdrive_path, "1") == 0)
    {
        printf("您选择的是需要处理动态CR3\n");
        mem::isCr3 = true;
    }
    else if (strcmp(customdrive_path, "2") == 0)
    {
        printf("您选择的是无需处理动态CR3\n");
        mem::isCr3 = false;
    }
    else
    {
        printf("无效的选择，视为不需要处理动态CR3\n");
        mem::isCr3 = false;
    }

    if (mem::isCr3)
    {
        char customdrive_path1[10];  // 调整大小，允许存储完整的用户输入
        printf("请选择CR3类型:\n 1.变种Cr3\n 2.正常Cr3\n");

        fgets(customdrive_path1, sizeof(customdrive_path1), stdin);  // 获取用户输入
        customdrive_path1[strcspn(customdrive_path1, "\n")] = 0;  // 去除换行符

        // 使用 strcmp 函数进行字符串内容比较
        if (strcmp(customdrive_path1, "1") == 0)
        {
            printf("您选择的是变种Cr3\n");
            mem::NewisCr3 = true;
        }
        else if (strcmp(customdrive_path1, "2") == 0)
        {
            printf("您选择的是正常Cr3\n");
            mem::NewisCr3 = false;
        }
        else
        {
            printf("无效的选择，视为正常Cr3\n");
            mem::NewisCr3 = false;
        }
    }

    

    DmaData::vHandle = mem::DMA_Initialize();
    if (DmaData::vHandle != 0)
    {
        std::cout << "DMA设备连接成功...." << std::endl;
    }
    else {
        std::cout << "DMA设备连接失败....在重新尝试链接" << std::endl;
    }

    while (DmaData::vHandle == 0)
    {
        DmaData::vHandle = mem::DMA_Initialize();
        if (DmaData::vHandle != 0)
        {
            std::cout << "DMA设备连接成功...." << std::endl;
        }
        else {
            std::cout << "DMA设备连接失败....在重新尝试链接" << std::endl;
        }
        Sleep(2000);
    }


    DmaData::PID = mem::Get_Process_Id(Process);
    mem::Baseaddr = mem::Get_Moduleaddr(DmaData::vHandle, DmaData::PID, Process);

    while (!mem::Baseaddr || !DmaData::PID)
    {
        VMMDLL_ConfigSet(DmaData::vHandle, VMMDLL_OPT_REFRESH_ALL, 1);
        std::cout << "等待游戏打开....或游戏已打开，获取不到base" << std::endl;

        if (!mem::isCr3)
        {
            printf("尝试修补CR3中\n");
            if (mem::FixCr3())
            {
                printf("修补成功，可继续读取\n");
            }
        }
        
        DmaData::PID = mem::Get_Process_Id(Process);
        mem::Baseaddr = mem::Get_Moduleaddr(DmaData::vHandle, DmaData::PID, Process);
        Sleep(10);
    }


    if (key.InitKeyboard())
    {
        std::cout << "热键状态获取成功" << std::endl;

    }
    else
    {
        std::cout << "热键状态获取失败，请尝试重启主机" << std::endl;
    }

    std::cout << "初始化完成....PID " << DmaData::PID << "模块" << mem::Baseaddr << std::endl;

    GameCamera.Initialize();//初始化分辨率
    px = GameCamera.ScreenSize.X / 2;//赋值px
    py = GameCamera.ScreenSize.Y / 2;//赋值py
    currentDir = std::filesystem::current_path();
    zdyfonts = listFontFiles(currentDir);
    RTModel::Init();

    std::thread A(GetData);
    std::thread B(ScatterData);
    std::thread C(ScatterCamera);
    std::thread D(ScatterBoxData);
    std::thread E(UpMode);
    std::thread F(AimThread);
    std::thread G(雷达线程);
    std::thread H(CR3线程);
   
    ImGUI_Init(GameCamera.ScreenSize.X, GameCamera.ScreenSize.Y);//IMGUI初始化
}
