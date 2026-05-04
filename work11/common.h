#pragma once
#ifndef COMMON_H
#define COMMON_H

// 通用头文件包含
#include <iostream>
#include <string>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <random>
#include <chrono>
#include <iomanip>
#include <queue>
#include <cstring>
#include <conio.h>
#include <Windows.h>

// 命名空间
using namespace std;

// 公共函数声明
void init_console(); // 初始化控制台，解决中文乱码

#endif // COMMON_H