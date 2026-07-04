#pragma once
#include <iostream>
#include <windows.h>
#include <string>

class KmBox
{
public:
    static bool Init(int com, int baud_rate);
    static void Move(int x, int y);
    static void Close();
    static void Clear();
    static int write(char* buf);
};
