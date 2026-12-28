#pragma once
#include <iostream>
#include <windows.h>
#include <string>

// KmBox BPro 串口适配器：把鼠标位移/按键等高层请求编码为设备文本命令。
// 本类只负责传输与协议，不决定何时移动、按键或进行节流。
class KmBox
{
public:
    // 打开指定 COM 口并设置波特率，同时发送初始化控制码和频率配置。
    static bool Init(int com, int baud_rate);

    // 请求设备产生(x,y)相对位移；设备执行与抖动控制由上层策略负责。
    static void Move(int x, int y);
    static void Close();

    // 向设备发送 Ctrl-C，中止当前正在执行的命令。
    static void Clear();

    // 直接写入以 NUL 结尾的原始协议文本，返回底层串口写入结果。
    static int write(char* buf);
};
