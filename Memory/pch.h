// Memory 模块的预编译头：集中引入 DMA SDK、Windows 与日志等稳定依赖，
// 避免各内存后端重复解析公共头文件；高频修改的实现细节不应放入此处。
// pch.h: This is a precompiled header file.
// Files listed below are compiled only once, improving build performance for future builds.
// This also affects IntelliSense performance, including code completion and many code browsing features.
// However, files listed here are ALL re-compiled if any one of them is updated between builds.
// Do not add files here that you will be updating frequently as this negates the performance advantage.

#ifndef PCH_H
#define PCH_H

//DMA
#include "libs/vmmdll.h"

// add headers that you want to pre-compile here
#include "framework.h"
#include <Windows.h>
#include <cstdio>
#include <sstream>
#include <fstream>
#include <filesystem>
#include "../Function/Logger.h"

// 兼容旧诊断回调的宏入口；新代码应直接使用带显式级别的日志函数。
#define LOG(...) LOG_DEBUG("Legacy", __VA_ARGS__)

#define THROW_EXCEPTION
#ifdef THROW_EXCEPTION
#define THROW(fmt, ...) throw std::runtime_error(fmt, ##__VA_ARGS__)
#endif

#endif //PCH_H
