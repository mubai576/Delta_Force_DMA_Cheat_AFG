#include "COM.h"
#include "KmBox.h"
#include <iostream>
#include <string>
#include <algorithm>
//#include "common/Data.h"
#include <thread>

// BPro 使用 ASCII 文本协议，命令格式为 "km.<动作>(参数)\r\n"。
// 这里只持有单个串口对象，所有接口都假定调用方已按需要的并发策略串行化。
_com myserial;

// 发送相对鼠标位移命令。
void Write(int x, int y)
{
    /*int Max = 127;
    x = (x > Max) ? Max : (x < -Max) ? -Max : x;
    y = (y > Max) ? Max : (y < -Max) ? -Max : y;*/

    char buff[1024];
    snprintf(buff, sizeof(buff), "km.move(%d,%d)\r\n", x, y);
    myserial.write(buff);
}

void ReadKmBox()
{
   /* while (GameData.Config.AimBot.Connected && GameData.Config.AimBot.Controller == 0)
    {
        Sleep(500);
        char buff[1024];
        myserial.read(buff, 100);
        std::cout << buff << std::endl;
    }*/
}

// 告诉设备主机屏幕尺寸，便于设备侧做边界处理。
void SetScreen(int w, int h)
{
    char buff[1024];
    snprintf(buff, sizeof(buff), "km.screen(%d, %d)\r\n", w, h);
    myserial.write(buff);
}

void Delay(int time)
{
    char buff[1024];
    snprintf(buff, sizeof(buff), "km.delay(%d)\r\n", time);
    myserial.write(buff);
}

// 配置设备内部报告/执行频率。
void SetFreq(int freq)
{
    char buff[1024];
    snprintf(buff, sizeof(buff), "km.freq(%d)\r\n", freq);
    myserial.write(buff);
}

void Reboot()
{
    char buff[1024];
    snprintf(buff, sizeof(buff), "km.reboot()\r\n");
    myserial.write(buff);
}

bool KmBox::Init(int com, int baud_rate)
{
    // 打开失败时仍会继续写入同步控制码，因此上层必须检查返回值后再使用设备。
    bool isOpen = myserial.open(com, baud_rate);
    char ctrlC = 0x03;
    char ctrlD = 0x04;
    myserial.write(&ctrlC, 1);
    Sleep(100);
    SetFreq(1000);
    Sleep(100);
    return isOpen;
}

void KmBox::Close()
{
    myserial.close();
}

void KmBox::Move(int x, int y)
{
    // 仅发送位移，不在这里等待设备完成；上层可依据 Bpro 延迟做输入节流。
    Write(x, y);
}

void KmBox::Clear()
{
    char ctrlC = 0x03;
    myserial.write(&ctrlC, 1);
}

int KmBox::write(char* buf)
{
    assert(buf);
    return myserial.write(buf, strlen(buf));
}
